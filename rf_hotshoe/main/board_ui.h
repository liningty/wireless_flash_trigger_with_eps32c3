#pragma once

#include <stdint.h>

#include "esp_err.h"

esp_err_t board_ui_start(void);
void board_ui_set_brightness(uint8_t level);
