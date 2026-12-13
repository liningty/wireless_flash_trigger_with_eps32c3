#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

enum {
    AD200_POWER_LIMIT = 8,
    V860_POWER_LIMIT = 7,
};

typedef struct {
    uint8_t channel;
    uint8_t radio_id;
    uint8_t power_a;
    uint8_t power_b;
    uint8_t confirmed;
    uint8_t delay;
} flash_settings_t;

typedef struct {
    flash_settings_t values;
    uint32_t revision;
    bool persistent;
} settings_snapshot_t;

esp_err_t settings_init(void);
settings_snapshot_t settings_get(void);
esp_err_t settings_save(flash_settings_t values, uint32_t revision);
