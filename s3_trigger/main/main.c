#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "inputs.h"
#include "radio.h"
#include "tk018f3716.h"
#include "ui_view.h"

_Static_assert((int)UI_WIDTH == (int)TK018_WIDTH, "panel width");

enum { TOP_INSET = 6, BOTTOM_INSET = 7, DRAW_HEIGHT = TK018_HEIGHT - TOP_INSET - BOTTOM_INSET,
       CORNER_RADIUS = 36, EDGE_FEATHER = 5, DISPLAY_REFRESH_MS = 950, SPLASH_HOLD_MS = 1200 };

enum { SETTINGS_NOTICE_US = 850000, NOTICE_US = 2200000, TEST_RESULT_US = 5000000 };

static const char *TAG = "s3_panel";
extern const uint8_t boot_splash[] asm("_binary_boot_splash_rgb565_start");

#ifdef S3_UART_FIXTURE
void uart_fixture_verify(void);
#endif
static ui_model_t panel = {.remote_panel = true, .lamp_level = 5};
static ui_page_t parent_page;
static int64_t notice_until;
static int64_t test_until;
static int64_t test_ack_at;
static uint32_t test_baseline;
static int64_t preset_confirm_until;
static uint16_t strip[UI_WIDTH * UI_STRIP];
static ui_page_t previous_page = -1;
static uint8_t previous_group;
static int logical_y(ui_page_t page, int row)
{
    // The S3 home toolbar lives in the status card. Omit the empty legacy
    // header and footer instead of shrinking the useful cards into the center.
    const int first = page == PAGE_HOME ? 38 : 0;
    const int end = page == PAGE_HOME ? 308 : UI_HEIGHT;
    return first + row * (end - first) / DRAW_HEIGHT;
}

typedef struct {
    bool down, canceled;
    int x_start, y_start, x, y;
    int64_t last_sample;
} gesture_t;

static void notice(const char *message)
{
    snprintf(panel.notice, sizeof(panel.notice), "%s", message);
    panel.notice_active = true;
    notice_until = panel.now_us + (panel.page == PAGE_SETTINGS || panel.page == PAGE_LIGHTING || panel.page == PAGE_LAMP
                                  ? SETTINGS_NOTICE_US : NOTICE_US);
}

static int clamp(int v, int low, int high)
{
    return v < low ? low : v > high ? high : v;
}

static int cycle(int value, int step, int count)
{
    return ((value + step) % count + count) % count;
}

static bool send_command(const char *command)
{
    if (panel.control_locked) {
        notice("LOCK / HOLD");
        return false;
    }
    if (!panel.remote_known) {
        notice("C3 OFFLINE");
        return false;
    }
    if (panel.test_state == UI_TEST_SENT || panel.test_state == UI_TEST_QUEUED) {
        notice("等待射频");
        return false;
    }
    if (!radio_send(command)) {
        notice("等待射频");
        return false;
    }
    // Show the result once the radio replies, so settings actions only flash once.
    if (panel.page != PAGE_SETTINGS && panel.page != PAGE_LIGHTING && panel.page != PAGE_LAMP) notice("正在下发");
    return true;
}

static void open_page(ui_page_t page, ui_page_t parent)
{
    panel.knob_edit = false;
    preset_confirm_until = 0;
    panel.page = page;
    parent_page = parent;
}

static void toggle_lock(void)
{
    panel.control_locked = !panel.control_locked;
    panel.knob_edit = false;
    notice(panel.control_locked ? "LOCK / HOLD" : "已恢复");
    ESP_LOGI(TAG, "Control lock: %s", panel.control_locked ? "on" : "off");
}

static void edit_multi(int row_step)
{
    const int step = row_step > 0 ? 1 : -1;
    const int row = row_step * step;
    multi_setting_t *draft = &panel.multi_edit;
    if (row == 1) draft->level = clamp(draft->level - 10 * step, MULTI_POWER_MIN, POWER_LIMIT);
    if (row == 3) draft->hz = clamp(draft->hz + step, 1, MULTI_HZ_MAX);
    const int max_count = settings_multi_max_count(draft->level, draft->hz);
    draft->count = clamp(draft->count + (row == 2 ? step : 0), 1, max_count);
}

static void request_test(void)
{
    if (!panel.rf.ready || panel.rf.firing || panel.rf.burst_running) {
        notice(panel.remote_known ? "射频未就绪" : "C3 OFFLINE");
        return;
    }
    const unsigned group = panel.settings.test_group;
    if (group && panel.settings.groups[group - 1].mode == GROUP_MODE_OFF) {
        notice("该组已关闭");
        return;
    }
    char command[16] = "FIRE ALL";
    if (group) snprintf(command, sizeof(command), "FIRE %c", 'A' + group - 1);
    if (send_command(command)) {
        panel.test_scope = group;
        panel.test_state = UI_TEST_SENT;
        test_baseline = panel.rf.console_tests;
        test_until = panel.now_us + TEST_RESULT_US;
        panel.notice_active = false;
    }
}

static void dispatch(ui_event_t event)
{
    if (event.action != ACT_NONE)
        ESP_LOGI(TAG, "UI page=%d action=%d argument=%d", panel.page, event.action, event.arg);
    const char group = 'A' + panel.group;
    char command[48];
    switch (event.action) {
    case ACT_NONE:
        return;
    case ACT_TEST:
        request_test();
        return;
    case ACT_BACK:
        if (panel.page == PAGE_MULTI || panel.page == PAGE_RECEIVER) {
            open_page(PAGE_GROUP, PAGE_HOME);
        } else if (panel.page == PAGE_LAMP) {
            open_page(PAGE_LIGHTING, PAGE_SETTINGS);
        } else {
            open_page(parent_page, PAGE_HOME);
        }
        return;
    case ACT_GROUP_SELECT:
        panel.group = event.arg;
        open_page(PAGE_GROUP, PAGE_HOME);
        return;
    case ACT_GROUP_NEXT:
        panel.group = cycle(panel.group, 1, GROUP_COUNT);
        panel.knob_edit = false;
        return;
    case ACT_SETTINGS_OPEN:
        open_page(PAGE_SETTINGS, PAGE_HOME);
        return;
    case ACT_LIGHTING_OPEN:
        open_page(PAGE_LIGHTING, PAGE_SETTINGS);
        return;
    case ACT_LAMP_OPEN:
        open_page(PAGE_LAMP, PAGE_LIGHTING);
        return;
    case ACT_LAMP_LEVEL:
        panel.lamp_level = clamp(panel.lamp_level + event.arg, 1, 10);
        return;
    case ACT_LAMP_SWITCH:
        snprintf(command, sizeof(command), "LAMP %c %d", group, event.arg);
        break;
    case ACT_LAMP_APPLY:
        snprintf(command, sizeof(command), "LEVEL %c %u", group, (unsigned)panel.lamp_level);
        break;
    case ACT_ZOOM_SET:
        snprintf(command, sizeof(command), "ZOOM %c %d", group, event.arg);
        break;
    case ACT_LIGHTING_SLOT:
        panel.lighting_slot = event.arg;
        preset_confirm_until = 0;
        return;
    case ACT_PRESET_SAVE:
        if (preset_confirm_until <= panel.now_us) {
            preset_confirm_until = panel.now_us + 3000000;
            notice("再按保存");
            return;
        }
        preset_confirm_until = 0;
        snprintf(command, sizeof(command), "PRESET SAVE %u", (unsigned)panel.lighting_slot + 1);
        break;
    case ACT_PRESET_LOAD:
        preset_confirm_until = 0;
        snprintf(command, sizeof(command), "PRESET LOAD %u", (unsigned)panel.lighting_slot + 1);
        break;
    case ACT_RATIO_STEP:
        preset_confirm_until = 0;
        snprintf(command, sizeof(command), "RATIO %c", event.arg > 0 ? '+' : '-');
        break;
    case ACT_CHANNEL_OPEN:
        open_page(PAGE_CHANNEL, panel.page);
        return;
    case ACT_ID_OPEN:
        panel.id_entry = 0;
        panel.id_digits = 0;
        open_page(PAGE_ID, panel.page);
        return;
    case ACT_RECEIVER_OPEN:
        open_page(PAGE_RECEIVER, PAGE_GROUP);
        return;
    case ACT_TEST_SCOPE_OPEN:
        open_page(PAGE_TEST_SCOPE, PAGE_HOME);
        return;
    case ACT_BURST_OPEN:
        panel.burst_count = panel.settings.burst_count;
        panel.burst_interval_ms = panel.settings.burst_interval_ms;
        open_page(PAGE_BURST, PAGE_HOME);
        return;
    case ACT_MULTI_OPEN:
        if (!settings_can_multi(&panel.settings, panel.group + 1)) {
            notice("仅一组可启用 Multi");
            return;
        }
        panel.multi_edit = panel.settings.multi;
        open_page(PAGE_MULTI, PAGE_GROUP);
        return;
    case ACT_MULTI_STEP:
        edit_multi(event.arg);
        return;
    case ACT_MULTI_SAVE:
        snprintf(command, sizeof(command), "MULTI %c %s %u %u", group,
                 settings_power_label(panel.multi_edit.level), panel.multi_edit.count, panel.multi_edit.hz);
        break;
    case ACT_MODE_M:
    case ACT_MODE_TTL:
    case ACT_MODE_OFF:
        if (event.action == ACT_MODE_TTL && panel.group > 2) {
            notice("D-F 仅支持手动");
            return;
        }
        panel.knob_edit = false;
        snprintf(command, sizeof(command), "MODE %c %s", group,
                 event.action == ACT_MODE_M ? "M" : event.action == ACT_MODE_TTL ? "TTL" : "OFF");
        break;
    case ACT_LEVEL_SELECT:
        panel.knob_edit = false;
        snprintf(command, sizeof(command), "POWER %c %s", group, settings_power_label(event.arg * 10));
        break;
    case ACT_RECEIVER_SET: {
        static const char *const receivers[] = {"GENERIC", "V860II", "AD200PRO", "AD200PROII"};
        snprintf(command, sizeof(command), "MODEL %c %s", group, receivers[event.arg]);
        break;
    }
    case ACT_TEST_SCOPE_SET:
        if (event.arg) snprintf(command, sizeof(command), "TESTGROUP %c", 'A' + event.arg - 1);
        else snprintf(command, sizeof(command), "TESTGROUP ALL");
        if (send_command(command)) open_page(PAGE_HOME, PAGE_HOME);
        return;
    case ACT_CH_MINUS:
    case ACT_CH_PLUS:
    case ACT_CH_SET: {
        const int step = event.action == ACT_CH_PLUS ? 1 : -1;
        const int channel = event.action == ACT_CH_SET ? event.arg :
                            cycle(panel.settings.channel - 1, step, 32) + 1;
        panel.knob_edit = false;
        snprintf(command, sizeof(command), "CH %d", channel);
        break;
    }
    case ACT_ID_DIGIT:
        if (panel.id_digits < 2) {
            panel.id_entry = panel.id_entry * 10 + event.arg;
            panel.id_digits++;
        }
        return;
    case ACT_ID_BACKSPACE:
        if (panel.id_digits) {
            panel.id_entry /= 10;
            panel.id_digits--;
        }
        return;
    case ACT_ID_OFF:
        panel.id_entry = 0;
        panel.id_digits = 2;
        return;
    case ACT_ID_CONFIRM:
        if (!panel.id_digits) return;
        snprintf(command, sizeof(command), "ID %u", panel.id_entry);
        if (send_command(command)) open_page(parent_page, PAGE_HOME);
        return;
    case ACT_HS_TOGGLE:
        snprintf(command, sizeof(command), "HS %s", panel.settings.hotshoe ? "OFF" : "ON");
        break;
    case ACT_SEQ_TOGGLE:
        snprintf(command, sizeof(command), "SEQ %s", panel.settings.full_sequence ? "FAST" : "FULL");
        break;
    case ACT_GAP_CYCLE:
        snprintf(command, sizeof(command), "GAP %d", panel.settings.sync_gap_ms == 1 ? 5 :
                 panel.settings.sync_gap_ms == 5 ? 20 : 1);
        break;
    case ACT_BRIGHTNESS_CYCLE:
        notice(panel.supply_mv > 0 ? "SYS V" : "SYS V --");
        return;
    case ACT_BOOT_POWER_TOGGLE:
        toggle_lock();
        return;
    case ACT_RESET_OPEN:
        radio_refresh();
        notice("正在刷新");
        return;
    case ACT_BURST_MINUS:
    case ACT_BURST_PLUS:
        panel.burst_count = clamp(panel.burst_count + (event.action == ACT_BURST_PLUS ? 1 : -1), 1, 9);
        return;
    case ACT_BURST_INT_MINUS:
    case ACT_BURST_INT_PLUS: {
        static const int intervals[] = {200, 300, 500, 1000, 2000, 5000};
        int index = 0;
        while (index < 5 && panel.burst_interval_ms > intervals[index]) ++index;
        index = clamp(index + (event.action == ACT_BURST_INT_PLUS ? 1 : -1), 0, 5);
        panel.burst_interval_ms = intervals[index];
        return;
    }
    case ACT_BURST_START:
        if (!panel.rf.ready || panel.rf.firing || panel.rf.burst_running ||
            settings_multi_group(&panel.settings)) {
            notice("请核对灯型与组别");
            return;
        }
        snprintf(command, sizeof(command), "BURST %u %u", panel.burst_count, panel.burst_interval_ms);
        break;
    case ACT_BURST_STOP:
        // STOP remains reachable while local controls are locked.
        if (!radio_send("STOP")) notice("等待射频");
        return;
    default:
        return;
    }
    send_command(command);
}

static void knob(input_event_t input)
{
    if (input.hold) {
        if (panel.page == PAGE_HOME || panel.control_locked) toggle_lock();
        else if (panel.knob_edit) panel.knob_edit = false;
        else dispatch((ui_event_t){ACT_BACK, 0});
        return;
    }
    if (input.turn != 0) {
        switch (panel.page) {
        case PAGE_HOME:
            panel.group = cycle(panel.group, input.turn, GROUP_COUNT);
            break;
        case PAGE_GROUP:
            if (panel.control_locked || panel.settings.groups[panel.group].mode == GROUP_MODE_MULTI) break;
            if (!panel.knob_edit) {
                panel.knob_level = panel.settings.groups[panel.group].level;
                panel.knob_edit = true;
            }
            panel.knob_level = clamp((panel.knob_level / 10 + input.turn) * 10,
                                     0, settings_power_limit(&panel.settings, panel.group + 1));
            break;
        case PAGE_CHANNEL:
            panel.knob_channel = cycle((panel.knob_edit ? panel.knob_channel :
                                        panel.settings.channel) - 1, input.turn, 32) + 1;
            panel.knob_edit = true;
            break;
        case PAGE_ID:
            panel.id_entry = cycle(panel.id_digits ? panel.id_entry : panel.settings.radio_id, input.turn, 100);
            panel.id_digits = 2;
            break;
        default:
            break;
        }
    }
    if (input.press) {
        if (panel.page == PAGE_HOME) dispatch((ui_event_t){ACT_GROUP_SELECT, panel.group});
        else if (panel.page == PAGE_GROUP && panel.knob_edit) {
            dispatch((ui_event_t){ACT_LEVEL_SELECT, panel.knob_level / 10});
        } else if (panel.page == PAGE_CHANNEL && panel.knob_edit) {
            dispatch((ui_event_t){ACT_CH_SET, panel.knob_channel});
        } else if (panel.page == PAGE_ID && panel.id_digits) dispatch((ui_event_t){ACT_ID_CONFIRM, 0});
        else dispatch((ui_event_t){ACT_BACK, 0});
    }
    if (input.test) request_test();
}

static void read_touch(gesture_t *gesture)
{
    tk018_touch_t point;
    if (tk018_touch_read(&point) != ESP_OK) {
        if (gesture->down && panel.now_us - gesture->last_sample > 100000) gesture->canceled = true;
        return;
    }
    gesture->last_sample = panel.now_us;
    if (point.down) {
        const int virtual_y = point.y < TOP_INSET || point.y >= TK018_HEIGHT - BOTTOM_INSET
                                ? -1 : logical_y(panel.page, point.y - TOP_INSET);
        if (!gesture->down) {
            gesture->down = true;
            gesture->x_start = TK018_WIDTH - 1 - point.x;
            gesture->y_start = virtual_y;
        }
        gesture->x = TK018_WIDTH - 1 - point.x;
        gesture->y = virtual_y;
        return;
    }
    if (gesture->down && !gesture->canceled && gesture->y_start >= 0 && gesture->y >= 0) {
        ESP_LOGI(TAG, "Touch page=%d logical=(%d,%d) to (%d,%d)", panel.page,
                 gesture->x_start, gesture->y_start, gesture->x, gesture->y);
        dispatch(ui_view_gesture(&panel, gesture->x_start, gesture->y_start, gesture->x, gesture->y));
    }
    gesture->down = gesture->canceled = false;
}

static int rounded_edge_inset(int edge_y, int depth)
{
    if (edge_y < depth) return TK018_WIDTH / 2;
    const int dy = CORNER_RADIUS - 1 - edge_y;
    if (dy <= 0) return depth;
    const int radius = CORNER_RADIUS - depth;
    int inset = depth;
    for (; inset < CORNER_RADIUS; ++inset) {
        const int dx = CORNER_RADIUS - 1 - inset;
        if (dx * dx + dy * dy < radius * radius) break;
    }
    return inset;
}

static uint16_t fade_edge(uint16_t wire_pixel, int coverage)
{
    const uint16_t pixel = __builtin_bswap16(wire_pixel);
    const unsigned r = ((pixel >> 11) * coverage + EDGE_FEATHER / 2) / EDGE_FEATHER;
    const unsigned g = (((pixel >> 5) & 63) * coverage + EDGE_FEATHER / 2) / EDGE_FEATHER;
    const unsigned b = ((pixel & 31) * coverage + EDGE_FEATHER / 2) / EDGE_FEATHER;
    return __builtin_bswap16((uint16_t)((r << 11) | (g << 5) | b));
}

static esp_err_t draw_panel(const ui_model_t *model, bool splash)
{
    const bool changed_view = previous_page != model->page ||
                              (model->page == PAGE_GROUP && previous_group != model->group);
    uint16_t *buffer = tk018_draw_buffer();
    const uint16_t background = __builtin_bswap16(ui_view_background(model->remote_panel));
    int strip_top = -1;
    for (int start = 0; start < TK018_SCAN_HEIGHT; start += TK018_MAX_ROWS) {
        const int rows = clamp(TK018_SCAN_HEIGHT - start, 1, TK018_MAX_ROWS);
        for (int offset = 0; offset < rows; ++offset) {
            const int row = start + offset;
            uint16_t *output = buffer + offset * TK018_SCAN_WIDTH;
            const int visible_y = TK018_HEIGHT - 1 - row;
            const int y = visible_y - TOP_INSET;
            if (visible_y < 0) {
                memset(output, 0, TK018_SCAN_WIDTH * sizeof(*output));
                continue;
            }
            const uint16_t *line = NULL;
            if (y >= 0 && y < DRAW_HEIGHT) {
                const int source = splash ? y * UI_HEIGHT / DRAW_HEIGHT : logical_y(model->page, y);
                const int top = source / UI_STRIP * UI_STRIP;
                if (top != strip_top) {
                    if (splash) ui_render_panel_splash(top, strip, boot_splash);
                    else ui_render_strip(model, top, strip);
                    strip_top = top;
                }
                line = strip + (source - top) * UI_WIDTH;
            }
            const int near_y = visible_y < TK018_HEIGHT / 2 ? visible_y : row;
            int insets[EDGE_FEATHER];
            for (int depth = 0; depth < EDGE_FEATHER; ++depth) {
                insets[depth] = rounded_edge_inset(near_y, depth);
            }
            for (int x = 0; x < TK018_WIDTH; ++x) {
                const int near_x = x < TK018_WIDTH / 2 ? x : TK018_WIDTH - 1 - x;
                uint16_t pixel = line ? line[x] : background;
                if (near_x < insets[EDGE_FEATHER - 1]) {
                    int coverage = 0;
                    while (coverage < EDGE_FEATHER && near_x >= insets[coverage]) ++coverage;
                    pixel = fade_edge(pixel, coverage);
                }
                output[TK018_WIDTH - 1 - x] = pixel;
            }
        }
        const esp_err_t err = tk018_draw(0, start, TK018_SCAN_WIDTH, rows, buffer);
        if (err != ESP_OK) return err;
    }
    if (splash) return ESP_OK;
    if (changed_view) {
        ESP_LOGI(TAG, "LCD full frame page=%d group=%c", model->page, 'A' + model->group);
    }
    previous_page = model->page;
    previous_group = model->group;
    return ESP_OK;
}

static void display_task(void *arg)
{
    QueueHandle_t updates = arg;
    ui_model_t model;
    xQueueReceive(updates, &model, portMAX_DELAY);
    for (;;) {
        const esp_err_t err = draw_panel(&model, false);
        if (err != ESP_OK) ESP_LOGE(TAG, "LCD refresh failed on page %d: %s", model.page, esp_err_to_name(err));

        // Repeat the last complete view during idle time, as in the panel fixture.
        ui_model_t next;
        if (xQueueReceive(updates, &next, pdMS_TO_TICKS(DISPLAY_REFRESH_MS)) == pdTRUE) {
            model = next;
        }
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(tk018_display_init());
    const esp_err_t splash_err = draw_panel(&panel, true);
    if (splash_err == ESP_OK) {
        ESP_LOGI(TAG, "Boot splash displayed");
        vTaskDelay(pdMS_TO_TICKS(SPLASH_HOLD_MS));
    } else {
        ESP_LOGW(TAG, "Boot splash failed: %s", esp_err_to_name(splash_err));
    }
    const bool touch_ok = tk018_touch_init() == ESP_OK;
    inputs_init();
    radio_init();
#ifdef S3_UART_FIXTURE
    uart_fixture_verify();
#endif
    settings_defaults(&panel.settings);
    memset(panel.settings.groups, 0, sizeof(panel.settings.groups));
    gesture_t gesture = {0};
    ui_model_t last_model = {0};
    bool previous_flash_indicator = false;
    int64_t adc_next = 0;
    QueueHandle_t display_updates = xQueueCreate(1, sizeof(ui_model_t));
    ESP_ERROR_CHECK(display_updates ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(display_task, "panel_lcd", 4096, display_updates, 4, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);
    xQueueOverwrite(display_updates, &panel);
    ESP_LOGI(TAG, "240x284 UI ready (18-row QSPI windows), touch bus %s", touch_ok ? "ready" : "unavailable");

    for (;;) {
        panel.now_us = esp_timer_get_time();
        radio_poll(&panel);
        panel.now_us = esp_timer_get_time();
        switch (radio_feedback()) {
        case RADIO_ACCEPTED: notice("已下发"); break;
        case RADIO_QUEUED_FIRE:
            panel.test_state = UI_TEST_QUEUED;
            test_ack_at = panel.now_us;
            break;
        case RADIO_REJECTED:
            if (panel.test_state == UI_TEST_SENT) panel.test_state = UI_TEST_REJECTED;
            else notice("设置失败");
            break;
        case RADIO_TIMEOUT:
            if (panel.test_state == UI_TEST_SENT) panel.test_state = UI_TEST_UNKNOWN;
            else notice("射频未同步");
            break;
        case RADIO_PRESET_EMPTY: notice("空预设"); break;
        case RADIO_RATIO_LIMIT: notice("已到功率限制"); break;
        case RADIO_LIGHTING_NOT_SENT: notice("已保存未发射"); break;
        case RADIO_PRESET_SAVED: notice("已保存"); break;
        case RADIO_LIGHTING_QUEUED: notice("C3 已接收"); break;
        default: break;
        }
        if (panel.test_state == UI_TEST_QUEUED && panel.now_us - test_ack_at >= 300000 &&
            panel.rf.console_tests == test_baseline + 1 &&
            panel.rf.console_test_group == panel.test_scope) {
            panel.test_state = panel.rf.console_test_ok ? UI_TEST_FIRED : UI_TEST_FAILED;
        } else if ((panel.test_state == UI_TEST_SENT || panel.test_state == UI_TEST_QUEUED) &&
                   (panel.now_us >= test_until || !panel.remote_known)) {
            panel.test_state = UI_TEST_UNKNOWN;
        }
        if (touch_ok) read_touch(&gesture);
        knob(inputs_poll(panel.now_us));
        if (panel.notice_active && panel.now_us >= notice_until) panel.notice_active = false;
        if (panel.now_us >= adc_next) {
            panel.supply_mv = inputs_supply_mv();
            adc_next = panel.now_us + 1000000;
        }
        const bool flash_indicator = panel.rf.fires && panel.now_us - panel.rf.last_fire_us < 700000;
        ui_model_t compared = panel;
        compared.now_us = 0;
        if (memcmp(&last_model, &compared, sizeof(compared)) != 0 ||
            previous_flash_indicator != flash_indicator) {
            xQueueOverwrite(display_updates, &panel);
            last_model = compared;
            previous_flash_indicator = flash_indicator;
        }
        vTaskDelay(pdMS_TO_TICKS(12));
    }
}
