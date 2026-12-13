#include "board_view.h"

#include <stddef.h>
#include <string.h>

#include "board_io.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "board"

static const uint8_t delays[] = {0, 1, 3, 5};
static board_screen_t screen;
static int64_t notice_until;

static void render(const void *state, int top, uint16_t *pixels)
{
    board_render_strip(state, top, pixels);
}

static uint8_t delay_index(uint8_t delay)
{
    for (uint8_t index = 0; index < sizeof(delays); ++index) {
        if (delays[index] == delay) {
            return index;
        }
    }
    return 0;
}

static void edit_preference(board_control_t control)
{
    const settings_snapshot_t current = settings_get();
    flash_settings_t next = current.values;
    const int step = control == BOARD_ROW1_LESS || control == BOARD_ROW2_LESS ||
                     control == BOARD_ROW3_LESS ? -1 : 1;
    if (control == BOARD_TEST_A || control == BOARD_TEST_B) {
        next.confirmed ^= 1U << (control - BOARD_TEST_A);
    } else if (screen.page == BOARD_PAIR) {
        if (control <= BOARD_ROW1_MORE) {
            next.channel = (next.channel - 1 + step + 32) % 32 + 1;
        } else {
            next.radio_id = (next.radio_id + step + 100) % 100;
        }
    } else if (control <= BOARD_ROW2_MORE) {
        const bool first = control <= BOARD_ROW1_MORE;
        uint8_t *power = first ? &next.power_a : &next.power_b;
        const int limit = first ? AD200_POWER_LIMIT : V860_POWER_LIMIT;
        const int adjusted = *power - step;
        if (adjusted >= 0 && adjusted <= limit) {
            *power = adjusted;
        }
    } else {
        const int index = delay_index(next.delay) + step;
        if (index >= 0 && index < (int)sizeof(delays)) {
            next.delay = delays[index];
        }
    }

    if (memcmp(&next, &current.values, sizeof(next)) == 0) {
        return;
    }
    const esp_err_t result = settings_save(next, current.revision);
    if (result == ESP_OK) {
        screen.notice = current.persistent ? BOARD_SAVED : BOARD_TEMPORARY;
    } else if (result == ESP_ERR_INVALID_STATE) {
        screen.notice = BOARD_CONFLICT;
    } else {
        screen.notice = BOARD_SAVE_FAILED;
        ESP_LOGW(TAG, "Settings change was not saved: %s", esp_err_to_name(result));
    }
    notice_until = esp_timer_get_time() + INT64_C(2200000);
}

static bool handle_touch(bool *was_down)
{
    board_touch_t touch;
    if (board_io_touch(&touch) != ESP_OK) {
        return false;
    }
    const bool down = touch.points != 0;
    const bool fresh = down && !*was_down;
    *was_down = down;
    if (!fresh || touch.points != 1) {
        return false;
    }
    const board_control_t control = board_touch_control(screen.page, &screen.trigger, touch.x, touch.y);
    if (control >= BOARD_TAB_FLASH && control <= BOARD_TAB_SETUP) {
        screen.page = control - BOARD_TAB_FLASH;
        screen.notice = BOARD_NO_NOTICE;
    } else if (control == BOARD_CHANNEL) {
        screen.page = BOARD_PAIR;
        screen.notice = BOARD_NO_NOTICE;
    } else if (control >= BOARD_DELAY_0 && control <= BOARD_DELAY_5) {
        screen.delay_index = control - BOARD_DELAY_0;
    } else if (control == BOARD_LOCK) {
        if (screen.trigger.phase == TRIGGER_LOCKED) {
            trigger_arm();
        } else {
            trigger_disarm();
        }
    } else if (control == BOARD_FIRE) {
        trigger_fire(delays[screen.delay_index] * 1000U);
    } else if (control != BOARD_NO_CONTROL) {
        edit_preference(control);
    }
    return control != BOARD_NO_CONTROL;
}

static void ui_task(void *arg)
{
    (void)arg;
    trigger_status_t last = {.phase = TRIGGER_FAULT, .pulses = UINT32_MAX};
    bool was_down = false;
    bool first_frame = true;
    uint32_t last_revision = 0;
    uint8_t saved_delay = UINT8_MAX;
    board_notice_t last_notice = BOARD_NO_NOTICE;
    while (true) {
        screen.trigger = trigger_status();
        const bool changed = handle_touch(&was_down);
        screen.trigger = trigger_status();
        const settings_snapshot_t settings = settings_get();
        screen.settings = settings.values;
        if (settings.values.delay != saved_delay) {
            saved_delay = settings.values.delay;
            screen.delay_index = delay_index(saved_delay);
        }
        if (screen.notice != BOARD_NO_NOTICE && esp_timer_get_time() >= notice_until) {
            screen.notice = BOARD_NO_NOTICE;
        }
        if (changed || screen.trigger.phase != last.phase || screen.trigger.pulses != last.pulses ||
            settings.revision != last_revision || screen.notice != last_notice ||
            (screen.trigger.remaining_ms + 999) / 1000 != (last.remaining_ms + 999) / 1000) {
            if (board_io_draw(render, &screen) != ESP_OK) {
                ESP_LOGE(TAG, "LCD transfer stopped");
                break;
            }
            if (first_frame) {
                ESP_LOGI(TAG, "ST7789 first frame sent (Chinese UI)");
                first_frame = false;
            }
            last = screen.trigger;
            last_revision = settings.revision;
            last_notice = screen.notice;
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    vTaskDelete(NULL);
}

esp_err_t board_ui_start(const panel_network_t *network)
{
    screen.network = network;
    ESP_RETURN_ON_ERROR(board_io_init(), TAG, "initialize board peripherals");
    return xTaskCreate(ui_task, "board UI", 4096, NULL, 3, NULL) == pdPASS
           ? ESP_OK : ESP_ERR_NO_MEM;
}
