#include "godox_property.h"

#include <stddef.h>
#include <string.h>

#include "godox_iq_tables.h"

enum { MAX_BODY_BYTES = 12 };

static bool encode_id(uint8_t radio_id, uint8_t *high, uint8_t *low)
{
    if (radio_id > 99) {
        return false;
    }
    const uint16_t encoded = (uint16_t)(50024u / (radio_id + 1u));
    *high = (uint8_t)(encoded >> 8);
    *low = (uint8_t)(encoded & 0xff);
    return true;
}

/* Build the 250 kbit/s shaped FSK frame for an arbitrary body. The last
 * symbol repeats the final body bit, matching the X1T captures. */
static bool emit_body(const uint8_t *body, unsigned body_bytes,
                      godox_iq_writer_t write, void *context)
{
    const unsigned body_bits = body_bytes * 8;
    const unsigned bit_count = body_bits + 1;
    if (!write || !body || body_bytes > MAX_BODY_BYTES || bit_count > 97) {
        return false;
    }
    enum { PULSE_SAMPLES = sizeof(godox_phase_step) / sizeof(godox_phase_step[0]) };
    const unsigned active_samples = (bit_count - 1) * SAMPLES_PER_BIT + PULSE_SAMPLES;
    if (LEADING_SAMPLES + active_samples >= GODOX_IQ_SAMPLES) {
        return false;
    }

    int signs[97];
    for (unsigned bit = 0; bit < body_bits; ++bit) {
        signs[bit] = body[bit / 8] & (0x80 >> (bit % 8)) ? -1 : 1;
    }
    signs[body_bits] = signs[body_bits - 1];

    uint32_t phase = 0;
    for (int index = 0; index < GODOX_IQ_SAMPLES; ++index) {
        int i = 0;
        int q = 0;
        const int sample = index - LEADING_SAMPLES;
        if (sample >= 0 && (unsigned)sample < active_samples) {
            const int latest = sample / SAMPLES_PER_BIT;
            int32_t step = 0;
            for (int bit = latest < 2 ? 0 : latest - 2;
                 bit <= latest && (unsigned)bit < bit_count; ++bit) {
                const int pulse_index = sample - bit * SAMPLES_PER_BIT;
                if (pulse_index < PULSE_SAMPLES) {
                    step += signs[bit] * godox_phase_step[pulse_index];
                }
            }
            phase += (uint32_t)step;
            const unsigned angle = phase >> (32 - PHASE_INDEX_BITS);
            int edge = sample < EDGE_SAMPLES ? sample : EDGE_SAMPLES;
            if ((unsigned)(active_samples - 1 - sample) < (unsigned)edge) {
                edge = active_samples - 1 - sample;
            }
            i = godox_sine[(angle + (1u << PHASE_INDEX_BITS) / 4) % (1u << PHASE_INDEX_BITS)] *
                edge / EDGE_SAMPLES;
            q = godox_sine[angle] * edge / EDGE_SAMPLES;
        }
        if (write(context, index, i, q)) {
            return false;
        }
    }
    return true;
}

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

bool godox_property_iq(godox_property_t property, uint8_t radio_id,
                       godox_iq_writer_t write, void *context)
{
    if (property.group > GROUP_COUNT) {
        return false;
    }
    uint8_t high, low;
    if (!encode_id(radio_id, &high, &low)) {
        return false;
    }
    const uint8_t group = property.group ? (uint8_t)(0x0a + property.group - 1) : 0x50;
    const uint8_t body[] = {0xaa, 0xaa, 0xaa, 0xaa, high, low, high, low,
                            0xa9, group, property.key, property.value};
    return emit_body(body, sizeof(body), write, context);
}

bool godox_short_iq(uint8_t command, uint8_t radio_id,
                    godox_iq_writer_t write, void *context)
{
    uint8_t high, low;
    if (!encode_id(radio_id, &high, &low) ||
        (command != 0x11 && command != 0x09 && command != 0x21 && command != 0x19)) {
        return false;
    }
    const uint8_t body[] = {0xaa, 0xaa, 0xaa, 0xaa, high, low, high, low,
                            0xd5, command};
    return emit_body(body, sizeof(body), write, context);
}

unsigned godox_group_properties(const settings_t *profile, uint8_t group,
                                bool standby,
                                godox_property_t out[GODOX_GROUP_PROPERTY_MAX])
{
    if (!profile || !out || group < 1 || group > GROUP_COUNT) {
        return 0;
    }
    const group_setting_t *setting = &profile->groups[group - 1];
    if (setting->mode == GROUP_MODE_MULTI) {
        out[0] = (godox_property_t){group, 0xb1, 2};
        out[1] = (godox_property_t){group, 0xbd, standby ? 0xff : profile->multi.level};
        if (standby) {
            return 2; /* mute with 0xBD=0xFF, no count/frequency needed */
        }
        out[2] = (godox_property_t){0, 0xbe, profile->multi.count};
        out[3] = (godox_property_t){0, 0xbf, profile->multi.hz};
        return 4;
    }

    const bool ttl = setting->mode == GROUP_MODE_TTL && !standby;
    uint8_t level = setting->level;
    const uint8_t limit = settings_power_limit(profile, group);
    if (level > limit) {
        level = limit;
    }
    const uint8_t value = (standby || setting->mode == GROUP_MODE_OFF) ? 0xff : level;
    out[0] = (godox_property_t){group, 0xb1, ttl ? 0 : 1};
    out[1] = (godox_property_t){group, ttl ? 0xb9 : 0xbc, value};
    return 2;
}
