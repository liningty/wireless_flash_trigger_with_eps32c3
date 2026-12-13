#include "godox_property.h"

#include <string.h>

#include "godox_iq_tables.h"

bool godox_power_value(const char *power, uint8_t *value)
{
    if (strncmp(power, "1/", 2) || power[2] < '1' || power[2] > '9') {
        return false;
    }

    const char *end = power + 2;
    unsigned denominator = 0;
    while (*end >= '0' && *end <= '9' && denominator <= 512) {
        denominator = denominator * 10 + (*end++ - '0');
    }
    if (denominator > 512 || (denominator & (denominator - 1))) {
        return false;
    }

    unsigned attenuation = 0;
    for (; denominator > 1; denominator >>= 1) {
        attenuation += 10;
    }
    if (*end) {
        if (!attenuation || strlen(end) != 4 || strncmp(end, "+0.", 3) ||
            end[3] < '1' || end[3] > '9') {
            return false;
        }
        attenuation -= end[3] - '0';
    }
    *value = (uint8_t)attenuation;
    return true;
}

unsigned godox_group_properties(const settings_t *profile, uint8_t group, bool standby,
                                godox_property_t out[GODOX_GROUP_PROPERTY_MAX])
{
    if (!group || group > GROUP_COUNT) return 0;
    const group_setting_t setting = profile->groups[group - 1];
    if (setting.mode == GROUP_MODE_MULTI) {
        out[0] = (godox_property_t){group, 0xb1, 2};
        out[1] = (godox_property_t){group, 0xbd, standby ? 0xff : profile->multi.level};
        if (standby) return 2;
        out[2] = (godox_property_t){0, 0xbe, profile->multi.count};
        out[3] = (godox_property_t){0, 0xbf, profile->multi.hz};
        return 4;
    }

    const bool off = standby || setting.mode == GROUP_MODE_OFF;
    const bool ttl = !off && setting.mode == GROUP_MODE_TTL;
    const uint8_t limit = settings_power_limit(group);
    const uint8_t level = setting.level > limit ? limit : setting.level;
    out[0] = (godox_property_t){group, 0xb1, ttl ? 0 : 1};
    out[1] = (godox_property_t){group, ttl ? 0xb9 : 0xbc, off ? 0xff : level};
    return 2;
}

bool godox_property_iq(godox_property_t property, godox_iq_writer_t write, void *context)
{
    if (property.group > GROUP_COUNT) {
        return false;
    }
    const uint8_t address = property.group ? 0x09 + property.group : 0x50;
    const uint8_t body[] = {0xaa, 0xaa, 0xaa, 0xaa, 0xc3, 0x68, 0xc3, 0x68,
                            0xa9, address, property.key, property.value};
    enum {
        BODY_BITS = sizeof(body) * 8,
        BIT_COUNT = BODY_BITS + 1,
        PULSE_SAMPLES = sizeof(godox_phase_step) / sizeof(godox_phase_step[0]),
        ACTIVE_SAMPLES = (BIT_COUNT - 1) * SAMPLES_PER_BIT + PULSE_SAMPLES,
        SINE_COUNT = 1 << PHASE_INDEX_BITS,
    };
    _Static_assert(LEADING_SAMPLES + ACTIVE_SAMPLES < GODOX_IQ_SAMPLES, "property frame fits RF buffer");

    int signs[BIT_COUNT];
    for (unsigned bit = 0; bit < BODY_BITS; ++bit) {
        signs[bit] = body[bit / 8] & (0x80 >> (bit % 8)) ? -1 : 1;
    }
    signs[BODY_BITS] = signs[BODY_BITS - 1];

    // Accumulate phase modulo one full turn as the shaped symbols overlap.
    uint32_t phase = 0;
    for (int index = 0; index < GODOX_IQ_SAMPLES; ++index) {
        int i = 0;
        int q = 0;
        const int sample = index - LEADING_SAMPLES;
        if (sample >= 0 && sample < ACTIVE_SAMPLES) {
            const int latest = sample / SAMPLES_PER_BIT;
            int32_t step = 0;
            for (int bit = latest < 2 ? 0 : latest - 2; bit <= latest && bit < BIT_COUNT; ++bit) {
                const int pulse_index = sample - bit * SAMPLES_PER_BIT;
                if (pulse_index < PULSE_SAMPLES) {
                    step += signs[bit] * godox_phase_step[pulse_index];
                }
            }
            phase += (uint32_t)step;
            const unsigned angle = phase >> (32 - PHASE_INDEX_BITS);
            int edge = sample < EDGE_SAMPLES ? sample : EDGE_SAMPLES;
            if (ACTIVE_SAMPLES - 1 - sample < edge) {
                edge = ACTIVE_SAMPLES - 1 - sample;
            }
            i = godox_sine[(angle + SINE_COUNT / 4) % SINE_COUNT] * edge / EDGE_SAMPLES;
            q = godox_sine[angle] * edge / EDGE_SAMPLES;
        }
        if (write(context, index, i, q)) {
            return false;
        }
    }
    return true;
}
