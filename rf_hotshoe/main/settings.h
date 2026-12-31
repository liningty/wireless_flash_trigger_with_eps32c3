#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* Attenuation / TTL level is stored in tenths of a stop below full power:
 * 0 = 1/1, 10 = 1/2, ... 70 = 1/128, 80 = 1/256, 90 = 1/512. */
enum {
    GROUP_COUNT = 6,
    LIGHTING_PRESET_COUNT = 6,
    ZOOM_STEP_COUNT = 11,
    GROUP_MODE_OFF = 0,
    GROUP_MODE_M = 1,
    GROUP_MODE_TTL = 2,
    GROUP_MODE_MULTI = 3,
    POWER_LIMIT = 90,
    MULTI_POWER_MIN = 20,
    MULTI_HZ_MAX = 99,
};

typedef enum {
    RECEIVER_GENERIC,
    RECEIVER_V860_II,
    RECEIVER_AD200_PRO,
    RECEIVER_AD200_PRO_II,
    RECEIVER_COUNT,
} receiver_model_t;

typedef struct {
    uint8_t mode;   /* GROUP_MODE_* */
    uint8_t level;  /* 0..90 */
} group_setting_t;

typedef struct {
    uint8_t level;  /* 20..90, tenths of a stop */
    uint8_t count;  /* 1..settings_multi_max_count() */
    uint8_t hz;     /* 1..99 */
} multi_setting_t;

typedef struct {
    group_setting_t groups[GROUP_COUNT]; /* A..F */
    uint8_t channel;                     /* 1..32, default 14 */
    uint8_t hotshoe;                     /* 1 = camera sync input enabled */
    uint8_t brightness;                  /* 0 low, 1 medium, 2 high */
    uint8_t sync_gap_ms;                 /* 1, 5 or 20 ms */
    uint8_t full_sequence;               /* 1 = prepare/trigger/release */
    uint8_t burst_count;                 /* 1..9 */
    uint16_t burst_interval_ms;          /* 200..5000 */
    uint8_t boot_apply_power;            /* 1 = push groups at boot */
    uint8_t legacy_padding;              /* keeps the 22-byte legacy layout */
    multi_setting_t multi;               /* Shared Multi parameters */
    uint8_t test_group;                  /* 0 = all, 1..GROUP_COUNT */
    uint8_t radio_id;                    /* 0 = OFF, 1..99 */
    uint8_t v2_padding;                  /* Keeps the previous 28-byte layout */
    uint8_t receivers[GROUP_COUNT];      /* receiver_model_t for each group */
} settings_t;

typedef struct {
    settings_t values;
    uint32_t revision;
    bool persistent;
} settings_snapshot_t;

void settings_defaults(settings_t *out);
esp_err_t settings_init(void);
settings_snapshot_t settings_get(void);
esp_err_t settings_save(const settings_t *next, uint32_t expected_revision);
esp_err_t settings_store_lighting(unsigned slot);
esp_err_t settings_read_lighting(unsigned slot, settings_t *next);
bool settings_shift_manual(settings_t *profile, int attenuation_step);
extern const uint8_t settings_zoom_steps[ZOOM_STEP_COUNT];

const char *settings_receiver_name(receiver_model_t receiver);
uint8_t settings_receiver_power_limit(receiver_model_t receiver);
bool settings_set_receiver(settings_t *profile, uint8_t group, receiver_model_t receiver);
uint8_t settings_power_limit(const settings_t *profile, uint8_t group); /* 1 = A, 6 = F */
uint8_t settings_multi_group(const settings_t *profile); /* 0 = inactive */
bool settings_can_multi(const settings_t *profile, uint8_t group);
const char *settings_power_label(uint8_t attenuation);
const char *settings_mode_label(uint8_t mode);
bool settings_parse_power(const char *text, uint8_t *attenuation);
uint8_t settings_multi_max_count(uint8_t level, uint8_t hz);
