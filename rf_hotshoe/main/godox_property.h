#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

enum { GODOX_IQ_SAMPLES = 16320, GODOX_GROUP_PROPERTY_MAX = 4 };

typedef struct {
    uint8_t group; /* 0 = broadcast, 1..6 = A..F */
    uint8_t key;
    uint8_t value;
} godox_property_t;

typedef int (*godox_iq_writer_t)(void *context, uint32_t sample, int i, int q);

bool godox_power_value(const char *power, uint8_t *value);
unsigned godox_group_properties(const settings_t *profile, uint8_t group, bool standby,
                                godox_property_t out[GODOX_GROUP_PROPERTY_MAX]);
bool godox_property_iq(godox_property_t property,
                       godox_iq_writer_t write, void *context);
