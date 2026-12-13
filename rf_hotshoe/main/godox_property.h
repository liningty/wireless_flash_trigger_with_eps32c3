#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { GODOX_IQ_SAMPLES = 16320 };

typedef int (*godox_iq_writer_t)(void *context, uint32_t sample, int i, int q);

bool godox_power_value(const char *power, uint8_t *value);
bool godox_property_iq(char group, uint8_t key, uint8_t value,
                       godox_iq_writer_t write, void *context);
