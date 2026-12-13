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

#define TAG "rf"

enum {
    IQ_SAMPLES = GODOX_IQ_SAMPLES,
    ON_US = 399,
    COPY_GAP_US = 2000,
    PROPERTY_GAP_MS = 20,
};

/* Buffer order must match tools/make_test_iq.py. */
enum frame { PREPARE, TEST, UNPREPARE, FRAME_COUNT };

extern const uint8_t iq_start[] asm("_binary_ch14_packed_bin_start");
extern const uint8_t iq_end[] asm("_binary_ch14_packed_bin_end");

typedef enum { JOB_FIRE, JOB_GROUP, JOB_APPLY_ALL, JOB_CHANNEL } job_type_t;

typedef struct {
    job_type_t type;
    rf_source_t source;
    int64_t request_us;
    int64_t edge_us;
    uint8_t group;
    uint8_t channel;
} rf_job_t;

static portMUX_TYPE radio_lock = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t jobs;
static rf_status_t status;
static bool test_resident;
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

static void emit_copies(unsigned count)
{
    for (unsigned copy = 0; copy < count; ++copy) {
        if (copy) {
            esp_rom_delay_us(COPY_GAP_US);
        }
        emit_frame();
    }
}

static esp_err_t load_frame(enum frame frame)
{
    /* ch14_packed.bin already has the RF bank's word layout, so a bulk copy
     * replaces 16,320 per-sample calls and keeps the compatibility sequence
     * inside one camera-sync window. */
    const void *words = iq_start + frame * IQ_SAMPLES * sizeof(uint32_t);
    return espsdrtx_load_words(words, IQ_SAMPLES);
}

/* Keep the trigger frame resident in the RF bank so a camera sync can emit it
 * without a 64 KiB reload. Loading a property frame overwrites the bank. */
static esp_err_t ensure_test_frame(void)
{
    if (test_resident) {
        return ESP_OK;
    }
    const esp_err_t err = load_frame(TEST);
    if (err == ESP_OK) {
        test_resident = true;
    }
    return err;
}

static bool transmit_property(uint8_t group, uint8_t key, uint8_t value)
{
    const char letter = (char)('A' + (group > 0 ? group - 1 : 0));
    test_resident = false;
    if (!godox_property_iq(letter, key, value, espsdrtx_put, NULL)) {
        return false;
    }
    emit_copies(2);
    return true;
}

static bool apply_group_now(uint8_t group)
{
    if (group < 1 || group > GROUP_COUNT) {
        return false;
    }
    const settings_snapshot_t snapshot = settings_get();
    const group_setting_t *setting = &snapshot.values.groups[group - 1];
    const uint8_t mode = setting->mode;
    uint8_t level = setting->level;
    if (level > settings_power_limit(group)) {
        level = settings_power_limit(group);
    }

    bool ok;
    if (mode == GROUP_MODE_OFF) {
        /* Manual mode + 0xFF puts the receiver in standby and excludes it
         * from the broadcast trigger until its next power/mode update. */
        ok = transmit_property(group, 0xb1, 1);
        if (ok) {
            vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS));
            ok = transmit_property(group, 0xbc, 0xff);
        }
    } else if (mode == GROUP_MODE_M) {
        ok = transmit_property(group, 0xb1, 1);
        if (ok) {
            vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS));
            ok = transmit_property(group, 0xbc, level);
        }
    } else {
        /* TTL mode. 0xB9 carries the flash exposure level; without camera
         * iTTL metering this is a fixed level, not a metered TTL result. */
        ok = transmit_property(group, 0xb1, 0);
        if (ok) {
            vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS));
            ok = transmit_property(group, 0xb9, level);
        }
    }
    if (ok) {
        vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS));
    }
    ensure_test_frame();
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

static void apply_all_now(void)
{
    for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
        apply_group_now(group);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void fire_now(rf_source_t source, int64_t edge_us, int64_t request_us)
{
    const settings_snapshot_t snapshot = settings_get();
    const bool camera = source == RF_SRC_HOTSHOE;
    int64_t test_us = 0;

    portENTER_CRITICAL(&status_lock);
    status.firing = true;
    portEXIT_CRITICAL(&status_lock);

    if (camera && !snapshot.values.full_sequence) {
        /* Camera-sync fast path: the TEST frame is already in the RF bank.
         * 2 copies 2 ms apart; the light fires on the first one. */
        if (ensure_test_frame() != ESP_OK) {
            ESP_LOGE(TAG, "cannot load TEST frame");
            goto done;
        }
        test_us = esp_timer_get_time();
        emit_frame();
        esp_rom_delay_us(COPY_GAP_US);
        emit_frame();
    } else {
        if (load_frame(PREPARE) != ESP_OK) {
            ESP_LOGE(TAG, "cannot load PREPARE frame");
            goto done;
        }
        test_resident = false;
        emit_frame();
        if (camera) {
            esp_rom_delay_us((uint32_t)snapshot.values.sync_gap_ms * 1000u);
        } else {
            vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS) + 1);
        }

        if (load_frame(TEST) != ESP_OK) {
            ESP_LOGE(TAG, "cannot load TEST frame");
            goto done;
        }
        test_us = esp_timer_get_time();
        emit_frame();
        esp_rom_delay_us(COPY_GAP_US);
        emit_frame();

        if (camera) {
            esp_rom_delay_us(5000);
        } else {
            vTaskDelay(pdMS_TO_TICKS(PROPERTY_GAP_MS) + 1);
        }
        if (load_frame(UNPREPARE) == ESP_OK) {
            test_resident = false;
            emit_frame();
            esp_rom_delay_us(COPY_GAP_US);
            emit_frame();
        }
        ensure_test_frame();
    }

    portENTER_CRITICAL(&status_lock);
    status.fires++;
    if (source == RF_SRC_HOTSHOE) {
        status.hotshoe_fires++;
    }
    status.last_fire_us = test_us;
    status.last_latency_us = (uint32_t)(test_us - (edge_us > 0 ? edge_us : request_us));
    if (source == RF_SRC_HOTSHOE) {
        status.last_hotshoe_latency_us = status.last_latency_us;
    }
    portEXIT_CRITICAL(&status_lock);

    ESP_LOGI(TAG, "FIRE src=%d ch=%u sequence=%s latency=%luus",
             (int)source, (unsigned)snapshot.values.channel,
             camera && !snapshot.values.full_sequence ? "fast" : "full",
             (unsigned long)status.last_latency_us);

done:
    portENTER_CRITICAL(&status_lock);
    status.firing = false;
    portEXIT_CRITICAL(&status_lock);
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
        rf_link_fire(RF_SRC_BURST);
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
        ESP_LOGI(TAG, "radio ready ch=%u id=off", (unsigned)initial.values.channel);
        if (initial.values.boot_apply_power) {
            for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
                const group_setting_t *g = &initial.values.groups[group - 1];
                ESP_LOGI(TAG, "boot group %c mode=%s level=%s",
                         (char)('A' + group - 1), settings_mode_label(g->mode),
                         settings_power_label(g->level));
            }
            apply_all_now();
        } else {
            ensure_test_frame();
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
            fire_now(job.source, job.edge_us, job.request_us);
            break;
        case JOB_GROUP:
            apply_group_now(job.group);
            break;
        case JOB_APPLY_ALL:
            apply_all_now();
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

void rf_link_fire_hotshoe(int64_t edge_us)
{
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
    const rf_job_t job = {.type = JOB_APPLY_ALL};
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

void rf_link_start_burst(void)
{
    if (burst_active || !status.ready) {
        return;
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
    }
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
