#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "rf_link.h"
#include "settings.h"

enum { UI_WIDTH = 240, UI_HEIGHT = 320, UI_STRIP = 16 };
enum { UI_SPLASH_WIDTH = 196, UI_SPLASH_HEIGHT = 226 };

typedef enum {
    PAGE_HOME,
    PAGE_GROUP,
    PAGE_BURST,
    PAGE_SETTINGS,
    PAGE_CHANNEL,
    PAGE_RESET,
    PAGE_MULTI,
    PAGE_TEST_SCOPE,
    PAGE_ID,
    PAGE_RECEIVER,
    PAGE_LIGHTING,
    PAGE_LAMP,
} ui_page_t;

typedef enum {
    UI_TEST_NONE,
    UI_TEST_SENT,
    UI_TEST_QUEUED,
    UI_TEST_FIRED,
    UI_TEST_REJECTED,
    UI_TEST_FAILED,
    UI_TEST_UNKNOWN,
} ui_test_state_t;

typedef struct {
    settings_t settings;
    rf_status_t rf;
    ui_page_t page;
    int64_t now_us;
    uint8_t group; /* 0 = A ... 5 = F, used by PAGE_GROUP */
    uint8_t burst_count;
    uint16_t burst_interval_ms;
    multi_setting_t multi_edit;
    uint8_t id_entry;
    uint8_t id_digits;
    bool dimmed;
    bool notice_active;
    char notice[28];
    bool remote_panel;
    bool remote_known;
    bool control_locked;
    bool knob_edit;
    uint8_t knob_level;
    uint8_t knob_channel;
    uint8_t lighting_slot;
    uint8_t lamp_level;
    uint8_t test_scope;
    ui_test_state_t test_state;
    int supply_mv;
} ui_model_t;

typedef enum {
    ACT_NONE = 0,
    ACT_TEST,
    ACT_BURST_OPEN,
    ACT_SETTINGS_OPEN,
    ACT_CHANNEL_OPEN,
    ACT_BACK,
    ACT_GROUP_SELECT, /* arg = 0..5 */
    ACT_MODE_M,
    ACT_MODE_TTL,
    ACT_MODE_OFF,
    ACT_LEVEL_SELECT, /* arg = index in the attenuation list */
    ACT_CH_MINUS,
    ACT_CH_PLUS,
    ACT_CH_SET, /* arg = channel */
    ACT_HS_TOGGLE,
    ACT_SEQ_TOGGLE,
    ACT_GAP_CYCLE,
    ACT_BRIGHTNESS_CYCLE,
    ACT_BOOT_POWER_TOGGLE,
    ACT_RESET_OPEN,
    ACT_RESET_CONFIRM,
    ACT_BURST_MINUS,
    ACT_BURST_PLUS,
    ACT_BURST_INT_MINUS,
    ACT_BURST_INT_PLUS,
    ACT_BURST_START,
    ACT_BURST_STOP,
    ACT_MULTI_OPEN,
    ACT_MULTI_STEP,
    ACT_MULTI_SAVE,
    ACT_TEST_SCOPE_OPEN,
    ACT_TEST_SCOPE_SET,
    ACT_ID_OPEN,
    ACT_ID_DIGIT,     /* arg = 0..9 */
    ACT_ID_OFF,
    ACT_ID_BACKSPACE,
    ACT_ID_CONFIRM,
    ACT_RECEIVER_OPEN,
    ACT_RECEIVER_SET,
    ACT_GROUP_NEXT,
    ACT_LIGHTING_OPEN,
    ACT_LIGHTING_SLOT,
    ACT_PRESET_SAVE,
    ACT_PRESET_LOAD,
    ACT_RATIO_STEP,
    ACT_LAMP_OPEN,
    ACT_LAMP_SWITCH,
    ACT_LAMP_LEVEL,
    ACT_LAMP_APPLY,
    ACT_ZOOM_SET,
} ui_action_t;

typedef struct {
    ui_action_t action;
    int arg;
} ui_event_t;

uint16_t ui_view_background(bool remote_panel);
void ui_render_strip(const ui_model_t *model, int top, uint16_t *pixels);
void ui_render_splash(int top, uint16_t *pixels);
void ui_render_panel_splash(int top, uint16_t *pixels, const uint8_t *artwork);
ui_event_t ui_view_touch(const ui_model_t *model, int x, int y);
ui_event_t ui_view_gesture(const ui_model_t *model, int x0, int y0, int x1, int y1);
