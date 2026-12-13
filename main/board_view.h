#pragma once

#include <stdint.h>
#include "board_io.h"
#include "interfaces.h"
#include "settings.h"
#include "trigger.h"


typedef enum { BOARD_FLASH, BOARD_PAIR, BOARD_SETUP } board_page_t;
typedef enum {
    BOARD_NO_NOTICE, BOARD_SAVED, BOARD_TEMPORARY, BOARD_SAVE_FAILED, BOARD_CONFLICT
} board_notice_t;

typedef enum {
    BOARD_NO_CONTROL,
    BOARD_TAB_FLASH, BOARD_TAB_PAIR, BOARD_TAB_SETUP,
    BOARD_CHANNEL,
    BOARD_DELAY_0, BOARD_DELAY_1, BOARD_DELAY_3, BOARD_DELAY_5,
    BOARD_LOCK, BOARD_FIRE,
    BOARD_ROW1_LESS, BOARD_ROW1_MORE,
    BOARD_ROW2_LESS, BOARD_ROW2_MORE,
    BOARD_ROW3_LESS, BOARD_ROW3_MORE,
    BOARD_TEST_A, BOARD_TEST_B,
} board_control_t;

typedef struct {
    trigger_status_t trigger;
    flash_settings_t settings;
    const panel_network_t *network;
    board_page_t page;
    board_notice_t notice;
    uint8_t delay_index;
} board_screen_t;

board_control_t board_touch_control(board_page_t page, const trigger_status_t *state, int x, int y);
void board_render_strip(const board_screen_t *screen, int top, uint16_t *pixels);

typedef enum {
    DIRECT_NONE, DIRECT_GROUP_A, DIRECT_GROUP_B, DIRECT_GROUP_C, DIRECT_GROUP_D, DIRECT_GROUP_E,
    DIRECT_MODEL, DIRECT_MORE, DIRECT_LESS, DIRECT_APPLY, DIRECT_LOCK, DIRECT_FIRE,
} direct_control_t;

typedef struct {
    unsigned group;
    unsigned stop;
    const char *model;
    const char *notice;
    bool armed;
} direct_screen_t;

direct_control_t board_direct_gesture(unsigned group, int x0, int y0, int x1, int y1);
void board_render_direct(const void *state, int top, uint16_t *pixels);
