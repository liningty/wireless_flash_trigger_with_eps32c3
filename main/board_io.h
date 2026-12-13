#pragma once

#include <stdint.h>

#include "esp_err.h"

enum { BOARD_WIDTH = 240, BOARD_HEIGHT = 320, BOARD_STRIP = 16 };

typedef struct {
    unsigned points;
    int x, y;
} board_touch_t;

typedef void (*board_io_renderer_t)(const void *state, int top, uint16_t *pixels);

esp_err_t board_io_init(void);
esp_err_t board_io_draw(board_io_renderer_t render, const void *state);
esp_err_t board_io_touch(board_touch_t *touch);
