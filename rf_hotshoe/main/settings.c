#include "settings.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char partition[] = "hotshoe";
static const char key[] = "profile_v2";
static const char legacy_key[] = "profile";
static SemaphoreHandle_t lock;
static nvs_handle_t storage;
static settings_snapshot_t current;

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
    for (unsigned index = 0; index < GROUP_COUNT; ++index) {
        const group_setting_t *group = &v->groups[index];
        if (group->mode > GROUP_MODE_MULTI || group->level > POWER_LIMIT) {
            return false;
        }
        /* Godox TTL/M is limited to A-C; MULTI is only on the AD200 Pro II group. */
        if (group->mode == GROUP_MODE_TTL && index > 2) {
            return false;
        }
        if (group->mode == GROUP_MODE_MULTI && index != AD200_PRO_II_GROUP - 1) {
            return false;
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

static bool load_blob(const char *name, settings_t *out)
{
    uint8_t raw[sizeof(settings_t)];
    size_t length = sizeof(raw);
    if (nvs_get_blob(storage, name, raw, &length) != ESP_OK ||
        length > sizeof(settings_t)) {
        return false;
    }
    settings_t candidate;
    settings_defaults(&candidate);
    memcpy(&candidate, raw, length);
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
    if (load_blob(key, &loaded) || load_blob(legacy_key, &loaded)) {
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

uint8_t settings_power_limit(uint8_t group)
{
    if (group == 1) {
        return 70; /* V860 II stops at 1/128 */
    }
    return POWER_LIMIT; /* AD200 Pro II and most X3-era heads reach 1/512 */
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
