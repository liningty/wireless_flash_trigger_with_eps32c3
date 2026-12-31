#include "rf_link.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "espsdrtx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "godox_property.h"
#include "hardware/port.h"
#include "settings.h"
#include "speaker.h"

#define TAG "rf"

enum {
    IQ_SAMPLES = GODOX_IQ_SAMPLES,
    ON_US = 399,
    COPY_GAP_US = 2000,
    PROPERTY_GAP_MS = 20,
    MULTI_RELEASE_GUARD_MS = 25,
};

/* Buffer order must match tools/pack_iq.py. */
enum frame { PREPARE, TEST, UNPREPARE, SHUTTER, FRAME_COUNT };

extern const uint8_t iq_start[] asm("_binary_ch14_packed_bin_start");
extern const uint8_t iq_end[] asm("_binary_ch14_packed_bin_end");

typedef enum { JOB_FIRE, JOB_GROUP, JOB_APPLY_ALL, JOB_CHANNEL, JOB_ID, JOB_MODIFIER } job_type_t;

typedef struct {
    job_type_t type;
    rf_source_t source;
    int64_t request_us;
    int64_t edge_us;
    uint8_t group;
    uint8_t channel;
    uint8_t property_key;
    uint8_t property_value;
} rf_job_t;

static portMUX_TYPE radio_lock = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t jobs;
static rf_status_t status;
static bool test_resident;
static uint8_t resident_id;
static bool multi_test_running;
static volatile bool burst_cancel;
static volatile bool burst_active;

/* Godox X channel centres, CH1..CH32, in units of 500 kHz. CH14 = 2434.5 MHz. */
static const uint16_t half_mhz[32] = {
    4826, 4829, 4832, 4836, 4839, 4842, 4846, 4849,
    4852, 4856, 4859, 4862, 4866, 4869, 4872, 4876,
    4879, 4882, 4886, 4889, 4892, 4896, 4899, 4902,
    4906, 4909, 4912, 4916, 4919, 4922, 4926, 4929,
};

static uint32_t channel_khz(uint8_t channel)
{
    if (channel < 1 || channel > 32) {
        channel = 14;
    }
    return (uint32_t)half_mhz[channel - 1] * 500u;
}

static int64_t IRAM_ATTR gate_frame(void)
{
    portENTER_CRITICAL(&radio_lock);
    const int64_t start = esp_timer_get_time();
    hw_loop_run(IQ_SAMPLES, ESPSDRTX_40MSPS);
    /* Stop before the 408 us loop wraps, otherwise the frame repeats. */
    esp_rom_delay_us(ON_US);
    hw_release();
    const int64_t elapsed = esp_timer_get_time() - start;
    portEXIT_CRITICAL(&radio_lock);
    return elapsed;
}

static int64_t emit_frame(void)
{
    hw_tx_take();
    const int64_t elapsed = gate_frame();
    hw_tx_off();
    hw_to_rx();
    return elapsed;
}

static bool emit_copies(unsigned count, int minimum_us)
{
    bool ok = true;
    for (unsigned copy = 0; copy < count; ++copy) {
        if (copy) {
            esp_rom_delay_us(COPY_GAP_US);
        }
        const int64_t elapsed = emit_frame();
        ok &= elapsed >= minimum_us && elapsed < 408;
    }
    return ok;
}

static esp_err_t load_frame(enum frame frame, uint8_t radio_id)
{
    test_resident = false;
    if (radio_id == 0) {
        /* ch14_packed.bin already has the RF bank's word layout, so a bulk
         * copy replaces 16,320 per-sample calls. */
        const void *words = iq_start + frame * IQ_SAMPLES * sizeof(uint32_t);
        return espsdrtx_load_words(words, IQ_SAMPLES);
    }
    static const uint8_t commands[] = {0x11, 0x09, 0x21, 0x19};
    return godox_short_iq(commands[frame], radio_id, espsdrtx_put, NULL)
           ? ESP_OK : ESP_FAIL;
}

/* Keep the trigger frame resident in the RF bank so a camera sync can emit it
 * without a 64 KiB reload or a frame regeneration. Loading a property frame
 * overwrites the bank. */
static esp_err_t ensure_test_frame(uint8_t radio_id)
{
    if (test_resident && resident_id == radio_id) {
        return ESP_OK;
    }
    const esp_err_t err = load_frame(TEST, radio_id);
    if (err == ESP_OK) {
        test_resident = true;
        resident_id = radio_id;
    }
    return err;
}

static bool transmit_property(godox_property_t property, uint8_t radio_id)
{
    test_resident = false;
    if (!godox_property_iq(property, radio_id, espsdrtx_put, NULL) ||
        !emit_copies(2, 397)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS) + 1);
    return true;
}

static bool transmit_profile(const settings_t *profile, uint8_t group, bool standby)
{
    godox_property_t properties[GODOX_GROUP_PROPERTY_MAX];
    const unsigned count = godox_group_properties(profile, group, standby, properties);
    for (unsigned i = 0; i < count; ++i) {
        if (!transmit_property(properties[i], profile->radio_id)) {
            return false;
        }
    }
    return count != 0;
}

static bool apply_group_now(uint8_t group)
{
    if (group < 1 || group > GROUP_COUNT) {
        return false;
    }
    const settings_snapshot_t snapshot = settings_get();
    const group_setting_t *setting = &snapshot.values.groups[group - 1];
    const uint8_t mode = setting->mode;
    uint8_t level = mode == GROUP_MODE_MULTI ? snapshot.values.multi.level : setting->level;
    const uint8_t limit = settings_power_limit(&snapshot.values, group);
    if (level > limit) {
        level = limit;
    }

    const bool sent = transmit_profile(&snapshot.values, group, false);
    const bool ok = (ensure_test_frame(snapshot.values.radio_id) == ESP_OK) && sent;
    portENTER_CRITICAL(&status_lock);
    status.last_power_us = esp_timer_get_time();
    status.last_power_ok = ok;
    status.last_power_group = group;
    status.last_power_att = level;
    portEXIT_CRITICAL(&status_lock);
    ESP_LOGI(TAG, "group %c %s %s %s", (char)('A' + group - 1),
             settings_mode_label(mode), settings_power_label(level),
             ok ? "ok" : "failed");
    return ok;
}

static void apply_groups_now(uint8_t mask)
{
    for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
        if (!(mask & (1u << (group - 1)))) continue;
        apply_group_now(group);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static bool prepare_test_groups(const settings_t *profile, uint8_t selected, uint8_t *muted)
{
    if (!selected) {
        const uint8_t multi_group = settings_multi_group(profile);
        return !multi_group || transmit_profile(profile, multi_group, false);
    }
    if (profile->groups[selected - 1].mode == GROUP_MODE_OFF) return false;
    for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
        if (group == selected) continue;
        /* Track even a partially transmitted standby sequence so it can be restored. */
        if (profile->groups[group - 1].mode != GROUP_MODE_OFF) {
            *muted |= 1U << (group - 1);
        }
        if (!transmit_profile(profile, group, true)) return false;
    }
    return transmit_profile(profile, selected, false);
}

static void restore_test_groups(const settings_t *profile, uint8_t muted)
{
    for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
        if ((muted & (1U << (group - 1))) && !transmit_profile(profile, group, false)) {
            ESP_LOGE(TAG, "cannot restore group %c after TEST", 'A' + group - 1);
        }
    }
}

static int64_t trigger_sequence(const settings_t *profile, bool camera)
{
    const bool full = !camera || profile->full_sequence;
    if (full) {
        test_resident = false;
        if (load_frame(PREPARE, profile->radio_id) != ESP_OK || !emit_copies(1, 393)) return 0;
        if (camera) esp_rom_delay_us((uint32_t)profile->sync_gap_ms * 1000u);
        else vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS) + 1);
    }

    /* The fast camera path normally already has TEST in the RF SRAM. */
    if (ensure_test_frame(profile->radio_id) != ESP_OK) return 0;
    const int64_t test_us = esp_timer_get_time();
    const bool ok = emit_copies(2, 393);
    if (full) {
        if (camera) esp_rom_delay_us(5000);
        else vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS) + 1);
        test_resident = false;
        if (load_frame(UNPREPARE, profile->radio_id) == ESP_OK) emit_copies(2, 393);
    }
    return ok ? test_us : 0;
}

static int64_t trigger_multi(const multi_setting_t *multi, uint8_t radio_id)
{
    /* X1T-N's camera path disables HSS and arms the receivers before D5 19. */
    if (!transmit_property((godox_property_t){0, 0xb3, 0}, radio_id) ||
        !transmit_property((godox_property_t){0, 0xb4, 2}, radio_id) ||
        load_frame(SHUTTER, radio_id) != ESP_OK) {
        return 0;
    }
    const int64_t shutter_us = esp_timer_get_time();
    const bool sent = emit_copies(2, 393);

    /* Keep the receiver armed and the other groups muted through the last pulse. */
    const unsigned train_ms = ((multi->count - 1u) * 1000u + multi->hz - 1u) / multi->hz;
    ESP_LOGI(TAG, "MULTI shutter D5 19 count=%u hz=%u release in %u ms",
             (unsigned)multi->count, (unsigned)multi->hz, train_ms + MULTI_RELEASE_GUARD_MS);
    vTaskDelay(pdMS_TO_TICKS(train_ms + MULTI_RELEASE_GUARD_MS) + 1);
    if (load_frame(UNPREPARE, radio_id) == ESP_OK) emit_copies(2, 393);
    return sent ? shutter_us : 0;
}

static void fire_now(const rf_job_t *job)
{
    const settings_t profile = settings_get().values;
    const bool camera = job->source == RF_SRC_HOTSHOE;
    const uint8_t multi_group = settings_multi_group(&profile);
    const bool multi_test = !camera && job->source != RF_SRC_BURST && multi_group &&
                            (!job->group || job->group == multi_group);
    uint8_t muted = 0;
    portENTER_CRITICAL(&status_lock);
    status.firing = true;
    multi_test_running = multi_test;
    portEXIT_CRITICAL(&status_lock);

    const bool prepared = camera || job->source == RF_SRC_BURST ||
                          ((!multi_test || transmit_property((godox_property_t){0, 0xc0, 2}, profile.radio_id)) &&
                           prepare_test_groups(&profile, job->group, &muted));
    int64_t test_us = 0;
    if (prepared) {
        test_us = multi_test ? trigger_multi(&profile.multi, profile.radio_id) : trigger_sequence(&profile, camera);
    }
    restore_test_groups(&profile, muted);
    if (multi_test || test_us || muted) ensure_test_frame(profile.radio_id);

    const uint32_t latency = test_us ?
        (uint32_t)(test_us - (job->edge_us > 0 ? job->edge_us : job->request_us)) : 0;
    portENTER_CRITICAL(&status_lock);
    if (test_us) {
        status.fires++;
        status.last_fire_us = test_us;
        status.last_latency_us = latency;
        if (camera) {
            status.hotshoe_fires++;
            status.last_hotshoe_latency_us = latency;
        }
    }
    status.firing = false;
    multi_test_running = false;
    if (job->source == RF_SRC_CONSOLE) {
        status.console_tests++;
        status.console_test_group = job->group;
        status.console_test_ok = test_us != 0;
    }
    portEXIT_CRITICAL(&status_lock);
    if (test_us) {
        if (camera || !job->group) {
            speaker_notify_pattern(1, true);
        } else {
            speaker_notify_pattern((uint8_t)job->group, false);
        }
    }
    if (test_us) {
        ESP_LOGI(TAG, "FIRE src=%d ch=%u sequence=%s scope=%c latency=%luus",
                 (int)job->source, (unsigned)profile.channel,
                 multi_test ? "multi" : camera && !profile.full_sequence ? "fast" : "full",
                 job->group ? 'A' + job->group - 1 : '*', (unsigned long)latency);
    } else {
        ESP_LOGE(TAG, "TEST failed scope=%u stage=%s", (unsigned)job->group,
                 prepared ? "trigger" : "configure groups");
    }
}

static void set_error(const char *message, esp_err_t err)
{
    portENTER_CRITICAL(&status_lock);
    status.failed = true;
    status.ready = false;
    if (message && err != ESP_OK) {
        snprintf(status.error, sizeof(status.error), "%s: %s", message, esp_err_to_name(err));
    } else {
        snprintf(status.error, sizeof(status.error), "%s", message ? message : "radio error");
    }
    portEXIT_CRITICAL(&status_lock);
}

static void burst_task(void *arg)
{
    (void)arg;
    const settings_snapshot_t snapshot = settings_get();
    int64_t next = esp_timer_get_time();
    for (uint8_t shot = 0; shot < snapshot.values.burst_count && !burst_cancel; ++shot) {
        const settings_snapshot_t live = settings_get();
        if (settings_multi_group(&live.values)) break;
        if (!rf_link_fire(RF_SRC_BURST)) break;
        next += (int64_t)snapshot.values.burst_interval_ms * 1000;
        while (esp_timer_get_time() < next && !burst_cancel) {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
    burst_active = false;
    burst_cancel = false;
    portENTER_CRITICAL(&status_lock);
    status.burst_running = false;
    portEXIT_CRITICAL(&status_lock);
    vTaskDelete(NULL);
}

static void rf_task(void *arg)
{
    (void)arg;
    const settings_snapshot_t initial = settings_get();
    esp_err_t err = espsdrtx_begin(channel_khz(initial.values.channel));
    if (err != ESP_OK) {
        set_error("radio init", err);
        ESP_LOGE(TAG, "radio init failed: %s", esp_err_to_name(err));
    } else {
        portENTER_CRITICAL(&status_lock);
        status.ready = true;
        status.failed = false;
        status.error[0] = 0;
        portEXIT_CRITICAL(&status_lock);
        ESP_LOGI(TAG, "radio ready ch=%u id=%s", (unsigned)initial.values.channel,
                 initial.values.radio_id ? "on" : "off");
        if (initial.values.boot_apply_power) {
            for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
                const group_setting_t *g = &initial.values.groups[group - 1];
                ESP_LOGI(TAG, "boot group %c mode=%s level=%s",
                         (char)('A' + group - 1), settings_mode_label(g->mode),
                         settings_power_label(g->level));
            }
            apply_groups_now((1u << GROUP_COUNT) - 1);
        } else {
            ensure_test_frame(initial.values.radio_id);
        }
    }

    for (;;) {
        rf_job_t job;
        if (xQueueReceive(jobs, &job, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (!status.ready) {
            continue;
        }
        switch (job.type) {
        case JOB_FIRE:
            fire_now(&job);
            break;
        case JOB_GROUP:
            apply_group_now(job.group);
            break;
        case JOB_APPLY_ALL:
            apply_groups_now(job.group);
            break;
        case JOB_MODIFIER: {
            const uint8_t id = settings_get().values.radio_id;
            const godox_property_t property = {job.group, job.property_key, job.property_value};
            const bool sent = transmit_property(property, id);
            const bool restored = ensure_test_frame(id) == ESP_OK;
            if (!sent || !restored) ESP_LOGW(TAG, "group %u modifier 0x%02x failed", job.group, job.property_key);
            break;
        }
        case JOB_ID:
            test_resident = false;
            ensure_test_frame(settings_get().values.radio_id);
            ESP_LOGI(TAG, "radio id refreshed: %s",
                     settings_get().values.radio_id ? "on" : "off");
            break;
        case JOB_CHANNEL: {
            const esp_err_t tune = espsdrtx_tune(channel_khz(job.channel), 0);
            if (tune != ESP_OK) {
                ESP_LOGE(TAG, "tune ch%u failed: %s", (unsigned)job.channel,
                         esp_err_to_name(tune));
            } else {
                ESP_LOGI(TAG, "tuned ch=%u %lu kHz", (unsigned)job.channel,
                         (unsigned long)channel_khz(job.channel));
            }
            break;
        }
        }
    }
}

esp_err_t rf_link_start(void)
{
    if (jobs) {
        return ESP_ERR_INVALID_STATE;
    }
    if ((size_t)(iq_end - iq_start) != FRAME_COUNT * IQ_SAMPLES * sizeof(uint32_t) ||
        IQ_SAMPLES > ESPSDRTX_MAX_SAMPLES || ((uintptr_t)iq_start & 1)) {
        return ESP_ERR_INVALID_SIZE;
    }
    jobs = xQueueCreate(8, sizeof(rf_job_t));
    if (!jobs) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(rf_task, "rf", 5120, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static bool post(const rf_job_t *job)
{
    if (!jobs) {
        return false;
    }
    if (xQueueSend(jobs, job, 0) != pdTRUE) {
        portENTER_CRITICAL(&status_lock);
        status.dropped++;
        portEXIT_CRITICAL(&status_lock);
        return false;
    }
    return true;
}

bool rf_link_fire(rf_source_t source)
{
    const rf_job_t job = {
        .type = JOB_FIRE,
        .source = source,
        .request_us = esp_timer_get_time(),
    };
    return rf_link_status().ready && post(&job);
}

bool rf_link_test(rf_source_t source, uint8_t group)
{
    if (group > GROUP_COUNT) return false;
    const rf_status_t live = rf_link_status();
    const settings_t profile = settings_get().values;
    if (!live.ready || live.firing || live.burst_running ||
        (group && profile.groups[group - 1].mode == GROUP_MODE_OFF)) return false;
    const rf_job_t job = {.type = JOB_FIRE, .source = source, .group = group,
                          .request_us = esp_timer_get_time()};
    return post(&job);
}

void rf_link_fire_hotshoe(int64_t edge_us)
{
    portENTER_CRITICAL(&status_lock);
    const bool blocked = multi_test_running;
    if (blocked) status.dropped++;
    portEXIT_CRITICAL(&status_lock);
    if (blocked) return;

    const rf_job_t job = {
        .type = JOB_FIRE,
        .source = RF_SRC_HOTSHOE,
        .request_us = esp_timer_get_time(),
        .edge_us = edge_us,
    };
    post(&job);
}

void rf_link_apply_group(uint8_t group)
{
    const rf_job_t job = {
        .type = JOB_GROUP,
        .group = group,
    };
    post(&job);
}

void rf_link_apply_all(void)
{
    rf_link_apply_groups((1u << GROUP_COUNT) - 1);
}

bool rf_link_apply_groups(uint8_t group_mask)
{
    const rf_job_t job = {.type = JOB_APPLY_ALL, .group = group_mask};
    return post(&job);
}

bool rf_link_set_modifier(uint8_t group, uint8_t key, uint8_t value)
{
    const rf_status_t live = rf_link_status();
    if (!group || group > GROUP_COUNT || !live.ready || live.firing || live.burst_running) return false;
    const rf_job_t job = {.type = JOB_MODIFIER, .group = group, .property_key = key, .property_value = value};
    return post(&job);
}

void rf_link_set_id(uint8_t radio_id)
{
    (void)radio_id;
    const rf_job_t job = {.type = JOB_ID};
    post(&job);
}

void rf_link_set_channel(uint8_t channel)
{
    const rf_job_t job = {
        .type = JOB_CHANNEL,
        .channel = channel,
    };
    post(&job);
}

bool rf_link_start_burst(void)
{
    const settings_snapshot_t live = settings_get();
    if (burst_active || !rf_link_status().ready || settings_multi_group(&live.values)) {
        return false;
    }
    burst_active = true;
    burst_cancel = false;
    portENTER_CRITICAL(&status_lock);
    status.burst_running = true;
    portEXIT_CRITICAL(&status_lock);
    if (xTaskCreate(burst_task, "burst", 3072, NULL, 4, NULL) != pdPASS) {
        burst_active = false;
        portENTER_CRITICAL(&status_lock);
        status.burst_running = false;
        portEXIT_CRITICAL(&status_lock);
        return false;
    }
    return true;
}

void rf_link_stop_burst(void)
{
    burst_cancel = true;
}

rf_status_t rf_link_status(void)
{
    portENTER_CRITICAL(&status_lock);
    rf_status_t snapshot = status;
    portEXIT_CRITICAL(&status_lock);
    return snapshot;
}
