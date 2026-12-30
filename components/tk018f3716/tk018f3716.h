#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

enum { TK018_WIDTH = 240, TK018_HEIGHT = 284, TK018_MAX_ROWS = 18 };
enum { TK018_SCAN_WIDTH = TK018_WIDTH, TK018_SCAN_HEIGHT = 320 };

typedef struct {
    int x;
    int y;
    bool down;
} tk018_touch_t;

esp_err_t tk018_display_init(void);
uint16_t *tk018_draw_buffer(void);
esp_err_t tk018_draw(int x, int y, int width, int height, const void *rgb565_be);
esp_err_t tk018_touch_init(void);
esp_err_t tk018_touch_read(tk018_touch_t *point);
