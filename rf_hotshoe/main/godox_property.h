#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

enum {
    GODOX_IQ_SAMPLES = 16320,
    GODOX_GROUP_PROPERTY_MAX = 4,
};

typedef struct {
    uint8_t group; /* 0 = all, 1..6 = A..F */
    uint8_t key;
    uint8_t value;
} godox_property_t;

typedef int (*godox_iq_writer_t)(void *context, uint32_t sample, int i, int q);

bool godox_power_value(const char *power, uint8_t *value);

/* radio_id: 0 = OFF, 1..99. The 16-bit air ID is 50024 / (radio_id + 1). */
bool godox_property_iq(godox_property_t property, uint8_t radio_id,
                       godox_iq_writer_t write, void *context);
bool godox_short_iq(uint8_t command, uint8_t radio_id,
                    godox_iq_writer_t write, void *context);

/* Mode/power properties for one group, or the standby (mute) sequence. */
unsigned godox_group_properties(const settings_t *profile, uint8_t group,
                                bool standby,
                                godox_property_t out[GODOX_GROUP_PROPERTY_MAX]);
