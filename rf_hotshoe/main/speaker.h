#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t speaker_start(void);

/* Queue a confirmation tone. beeps = group index (A=1 .. F=6); long_tone is
 * used for ALL/camera triggers. Non-blocking; the player task owns I2S. */
void speaker_notify_pattern(uint8_t beeps, bool long_tone);
