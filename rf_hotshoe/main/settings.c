#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char partition[] = "hotshoe";
static const char key[] = "profile_v3";
static const char previous_key[] = "profile_v2";
static const char legacy_key[] = "profile";
static SemaphoreHandle_t lock;
static nvs_handle_t storage;
static settings_snapshot_t current;

enum { PROFILE_V1_SIZE = 22, PROFILE_V2_MULTI_SIZE = 26, PROFILE_V2_ID_SIZE = 28 };
_Static_assert(offsetof(settings_t, multi) == PROFILE_V1_SIZE, "v1 layout");
_Static_assert(offsetof(settings_t, radio_id) == PROFILE_V2_MULTI_SIZE, "v2 Multi layout");
_Static_assert(offsetof(settings_t, receivers) == PROFILE_V2_ID_SIZE, "v2 ID layout");
_Static_assert(sizeof(settings_t) == 34, "v3 layout");

static const struct {
    const char *name;
    uint8_t power_limit;
} receiver_models[RECEIVER_COUNT] = {
    [RECEIVER_GENERIC] = {"Generic", 90},
    [RECEIVER_V860_II] = {"V860 II", 70},
    [RECEIVER_AD200_PRO] = {"AD200 Pro", 80},
    [RECEIVER_AD200_PRO_II] = {"AD200 Pro II", 90},
};

void settings_defaults(settings_t *out)
{
    *out = (settings_t){
        .groups = {
            {GROUP_MODE_M, 70},   /* A: V860 II */
            {GROUP_MODE_M, 70},   /* B: AD200 Pro II */
            {GROUP_MODE_OFF, 70}, /* C */
            {GROUP_MODE_OFF, 70}, /* D */
            {GROUP_MODE_OFF, 70}, /* E */
            {GROUP_MODE_OFF, 70}, /* F */
        },
        .channel = 14,
        .hotshoe = 1,
        .brightness = 2,
        .sync_gap_ms = 1,
        .full_sequence = 0,
        .burst_count = 3,
        .burst_interval_ms = 500,
        .boot_apply_power = 1,
        .legacy_padding = 0,
        .multi = {.level = 70, .count = 3, .hz = 5},
        .test_group = 0,
        .radio_id = 0,
        .receivers = {RECEIVER_V860_II, RECEIVER_AD200_PRO_II},
    };
}

/* MAX count for the AD200 Pro II MULTI mode, from its power/Hz table. */
static const uint8_t multi_upper_hz[] = {1, 2, 3, 4, 5, 7, 9, 10, 11, 14, 19, 50, 99};
static const uint8_t multi_counts[6][13] = {
    {7, 6, 5, 4, 4, 3, 3, 2, 2, 2, 2, 2, 2},
    {14, 14, 12, 10, 8, 6, 5, 4, 4, 4, 4, 4, 4},
    {30, 30, 30, 20, 20, 20, 10, 8, 8, 8, 8, 8, 8},
    {60, 60, 60, 50, 50, 40, 30, 20, 20, 20, 18, 16, 12},
    {90, 90, 90, 80, 80, 70, 60, 50, 40, 40, 35, 30, 20},
    {90, 90, 90, 90, 90, 90, 80, 70, 70, 60, 50, 40, 40},
};

uint8_t settings_multi_max_count(uint8_t level, uint8_t hz)
{
    if (level < MULTI_POWER_MIN || level > POWER_LIMIT || level % 10 != 0 ||
        hz == 0 || hz > MULTI_HZ_MAX) {
        return 0;
    }
    unsigned row = (level > 70 ? 70 : level) / 10 - 2;
    unsigned column = 0;
    while (column < 12 && multi_upper_hz[column] < hz) {
        ++column;
    }
    return multi_counts[row][column];
}

static bool valid(const settings_t *v)
{
    if (v->channel < 1 || v->channel > 32 || v->radio_id > 99 ||
        v->hotshoe > 1 || v->brightness > 2 ||
        (v->sync_gap_ms != 1 && v->sync_gap_ms != 5 && v->sync_gap_ms != 20) ||
        v->full_sequence > 1 || v->burst_count < 1 || v->burst_count > 9 ||
        v->burst_interval_ms < 200 || v->burst_interval_ms > 5000 ||
        v->boot_apply_power > 1 || v->test_group > GROUP_COUNT) {
        return false;
    }
    bool multi_active = false;
    for (unsigned index = 0; index < GROUP_COUNT; ++index) {
        const group_setting_t *group = &v->groups[index];
        if (v->receivers[index] >= RECEIVER_COUNT || group->mode > GROUP_MODE_MULTI ||
            group->level > settings_power_limit(v, index + 1)) {
            return false;
        }
        /* Fixed-exposure TTL uses A–C. Multi count and frequency are broadcast. */
        if (group->mode == GROUP_MODE_TTL && index > 2) {
            return false;
        }
        if (group->mode == GROUP_MODE_MULTI) {
            if (multi_active || v->receivers[index] != RECEIVER_AD200_PRO_II) return false;
            multi_active = true;
        }
    }
    if (v->multi.level < MULTI_POWER_MIN || v->multi.level > POWER_LIMIT ||
        v->multi.level % 10 != 0 || v->multi.hz == 0 || v->multi.hz > MULTI_HZ_MAX) {
        return false;
    }
    const uint8_t maximum = settings_multi_max_count(v->multi.level, v->multi.hz);
    if (v->multi.count < 1 || v->multi.count > maximum) {
        return false;
    }
    return true;
}

static bool load_blob(const char *name, size_t expected_length, size_t alternate_length,
                      settings_t *out)
{
    uint8_t raw[sizeof(settings_t)];
    size_t length = sizeof(raw);
    if (nvs_get_blob(storage, name, raw, &length) != ESP_OK ||
        length == 0 || (length != expected_length && length != alternate_length)) {
        return false;
    }
    settings_t candidate;
    settings_defaults(&candidate);
    memcpy(&candidate, raw, length);
    candidate.legacy_padding = 0;
    candidate.v2_padding = 0;
    if (length < sizeof(settings_t)) {
        for (unsigned index = 0; index < GROUP_COUNT; ++index) {
            const uint8_t limit = settings_power_limit(&candidate, index + 1);
            if (candidate.groups[index].level > limit && candidate.groups[index].level <= POWER_LIMIT) {
                candidate.groups[index].level = limit;
            }
        }
    }
    if (!valid(&candidate)) {
        return false;
    }
    *out = candidate;
    return true;
}

esp_err_t settings_init(void)
{
    lock = xSemaphoreCreateMutex();
    if (!lock) {
        return ESP_ERR_NO_MEM;
    }
    settings_defaults(&current.values);
    current.revision = 1;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_open(partition, NVS_READWRITE, &storage);
    if (err != ESP_OK) {
        return err;
    }
    current.persistent = true;

    settings_t loaded;
    if (load_blob(key, sizeof(settings_t), 0, &loaded) ||
        load_blob(previous_key, PROFILE_V2_ID_SIZE, PROFILE_V2_MULTI_SIZE, &loaded) ||
        load_blob(legacy_key, PROFILE_V1_SIZE, 0, &loaded)) {
        current.values = loaded;
        ++current.revision;
    }
    return ESP_OK;
}

settings_snapshot_t settings_get(void)
{
    if (!lock) {
        return current;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    settings_snapshot_t snapshot = current;
    xSemaphoreGive(lock);
    return snapshot;
}

esp_err_t settings_save(const settings_t *next, uint32_t expected_revision)
{
    if (!next || !valid(next)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!lock) {
        return ESP_ERR_INVALID_STATE;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    esp_err_t err = ESP_OK;
    if (expected_revision != current.revision) {
        err = ESP_ERR_INVALID_STATE;
    } else if (memcmp(next, &current.values, sizeof(*next)) != 0) {
        if (current.persistent) {
            err = nvs_set_blob(storage, key, next, sizeof(*next));
            if (err == ESP_OK) {
                err = nvs_commit(storage);
            }
        }
        if (err == ESP_OK) {
            current.values = *next;
            ++current.revision;
        }
    }
    xSemaphoreGive(lock);
    return err;
}

static const char *const lighting_keys[LIGHTING_PRESET_COUNT] = {
    "lighting_1", "lighting_2", "lighting_3", "lighting_4", "lighting_5", "lighting_6",
};

const uint8_t settings_zoom_steps[ZOOM_STEP_COUNT] = {0, 20, 24, 28, 35, 50, 70, 80, 105, 135, 200};

esp_err_t settings_store_lighting(unsigned slot)
{
    if (slot >= LIGHTING_PRESET_COUNT) return ESP_ERR_INVALID_ARG;
    if (!lock) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(lock, portMAX_DELAY);
    esp_err_t err = ESP_ERR_INVALID_STATE;
    if (current.persistent) {
        err = nvs_set_blob(storage, lighting_keys[slot], &current.values, sizeof(current.values));
        if (err == ESP_OK) err = nvs_commit(storage);
    }
    xSemaphoreGive(lock);
    return err;
}

esp_err_t settings_read_lighting(unsigned slot, settings_t *next)
{
    if (slot >= LIGHTING_PRESET_COUNT || !next) return ESP_ERR_INVALID_ARG;
    if (!lock) return ESP_ERR_INVALID_STATE;
    settings_t saved;
    xSemaphoreTake(lock, portMAX_DELAY);
    const bool loaded = current.persistent && load_blob(lighting_keys[slot], sizeof(saved), 0, &saved);
    xSemaphoreGive(lock);
    if (!loaded) return ESP_FAIL;
    memcpy(next->groups, saved.groups, sizeof(next->groups));
    memcpy(next->receivers, saved.receivers, sizeof(next->receivers));
    next->multi = saved.multi;
    return ESP_OK;
}

bool settings_shift_manual(settings_t *profile, int attenuation_step)
{
    if (!profile || (attenuation_step != -10 && attenuation_step != 10)) return false;
    bool any = false;
    for (unsigned i = 0; i < GROUP_COUNT; ++i) {
        if (profile->groups[i].mode != GROUP_MODE_M) continue;
        const int level = profile->groups[i].level + attenuation_step;
        if (level < 0 || level > settings_power_limit(profile, i + 1)) return false;
        any = true;
    }
    if (!any) return false;
    for (unsigned i = 0; i < GROUP_COUNT; ++i) {
        if (profile->groups[i].mode == GROUP_MODE_M) profile->groups[i].level += attenuation_step;
    }
    return true;
}

const char *settings_receiver_name(receiver_model_t receiver)
{
    return (unsigned)receiver < RECEIVER_COUNT ? receiver_models[receiver].name : "";
}

bool settings_set_receiver(settings_t *profile, uint8_t group, receiver_model_t receiver)
{
    if (!group || group > GROUP_COUNT || (unsigned)receiver >= RECEIVER_COUNT) return false;
    const unsigned index = group - 1;
    profile->receivers[index] = receiver;
    group_setting_t *setting = &profile->groups[index];
    const uint8_t limit = settings_power_limit(profile, group);
    if (setting->level > limit) {
        setting->level = limit;
        setting->mode = GROUP_MODE_OFF;
    }
    if (setting->mode == GROUP_MODE_MULTI && receiver != RECEIVER_AD200_PRO_II) {
        setting->mode = GROUP_MODE_OFF;
    }
    return true;
}

uint8_t settings_power_limit(const settings_t *profile, uint8_t group)
{
    if (!group || group > GROUP_COUNT) return POWER_LIMIT;
    return settings_receiver_power_limit(profile->receivers[group - 1]);
}

uint8_t settings_receiver_power_limit(receiver_model_t receiver)
{
    return (unsigned)receiver < RECEIVER_COUNT ? receiver_models[receiver].power_limit : POWER_LIMIT;
}

uint8_t settings_multi_group(const settings_t *profile)
{
    for (uint8_t group = 1; group <= GROUP_COUNT; ++group) {
        if (profile->groups[group - 1].mode == GROUP_MODE_MULTI) return group;
    }
    return 0;
}

bool settings_can_multi(const settings_t *profile, uint8_t group)
{
    if (!group || group > GROUP_COUNT || profile->receivers[group - 1] != RECEIVER_AD200_PRO_II) {
        return false;
    }
    const uint8_t active = settings_multi_group(profile);
    return !active || active == group;
}

const char *settings_power_label(uint8_t attenuation)
{
    switch (attenuation) {
    case 0: return "1/1";
    case 10: return "1/2";
    case 20: return "1/4";
    case 30: return "1/8";
    case 40: return "1/16";
    case 50: return "1/32";
    case 60: return "1/64";
    case 70: return "1/128";
    case 80: return "1/256";
    case 90: return "1/512";
    default: return "--";
    }
}

const char *settings_mode_label(uint8_t mode)
{
    switch (mode) {
    case GROUP_MODE_M: return "手动";
    case GROUP_MODE_TTL: return "TTL";
    case GROUP_MODE_MULTI: return "Multi";
    default: return "关闭";
    }
}

bool settings_parse_power(const char *text, uint8_t *attenuation)
{
    if (!text || !attenuation || strncmp(text, "1/", 2) != 0 ||
        text[2] < '1' || text[2] > '9') {
        return false;
    }
    const char *end = text + 2;
    unsigned denominator = 0;
    while (*end >= '0' && *end <= '9' && denominator <= 512) {
        denominator = denominator * 10 + (unsigned)(*end++ - '0');
    }
    if (denominator > 512 || (denominator & (denominator - 1))) {
        return false;
    }
    unsigned value = 0;
    for (; denominator > 1; denominator >>= 1) {
        value += 10;
    }
    if (*end) {
        if (!value || strlen(end) != 4 || strncmp(end, "+0.", 3) != 0 ||
            end[3] < '1' || end[3] > '9') {
            return false;
        }
        value -= (unsigned)(end[3] - '0');
    }
    if (value > POWER_LIMIT) {
        return false;
    }
    *attenuation = (uint8_t)value;
    return true;
}
