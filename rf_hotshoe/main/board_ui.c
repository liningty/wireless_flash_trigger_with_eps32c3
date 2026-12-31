#include "board_ui.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hotshoe.h"
#include "rf_link.h"
#include "settings.h"
#include "ui_view.h"

#define TAG "panel"

enum {
    LCD_SCLK = 3, LCD_MOSI = 5, LCD_CS = 4, LCD_DC = 6, LCD_BACKLIGHT = 2,
    TOUCH_SDA = 0, TOUCH_SCL = 1, TOUCH_ADDRESS = 0x38,
    IDLE_DIM_US = 60000000,
};

static uint16_t *pixels;
static esp_lcd_panel_handle_t lcd;
static SemaphoreHandle_t transfer_done;
static bool touch_enabled;
static bool backlight_pwm;
static uint8_t base_brightness = 2;
static bool dimmed;
static ui_model_t model;
static int64_t notice_until;
static int64_t last_touch_us;
static ui_page_t back_page = PAGE_HOME;

static bool lcd_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *arg)
{
    (void)io;
    (void)event;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(arg, &woken);
    return woken == pdTRUE;
}

static int backlight_duty(uint8_t level, bool dim)
{
    if (dim) {
        return 236;
    }
    switch (level) {
    case 0: return 200;
    case 1: return 120;
    default: return 0;
    }
}

static void backlight_apply(uint8_t level, bool dim)
{
    const int duty = backlight_duty(level, dim);
    if (backlight_pwm) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)duty);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    } else {
        gpio_set_level(LCD_BACKLIGHT, duty ? 1 : 0);
    }
}

static esp_err_t backlight_init(uint8_t level)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t channel = {
        .gpio_num = LCD_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 255,
        .hpoint = 0,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err == ESP_OK) {
        err = ledc_channel_config(&channel);
    }
    backlight_pwm = err == ESP_OK;
    if (!backlight_pwm) {
        ESP_LOGW(TAG, "LEDC unavailable (%s), using GPIO backlight", esp_err_to_name(err));
        ESP_RETURN_ON_ERROR(gpio_set_direction(LCD_BACKLIGHT, GPIO_MODE_OUTPUT), TAG, "backlight direction");
        ESP_RETURN_ON_ERROR(gpio_set_level(LCD_BACKLIGHT, 1), TAG, "backlight off");
    }
    backlight_apply(level, false);
    return ESP_OK;
}

static esp_err_t draw(void)
{
    for (int top = 0; top < UI_HEIGHT; top += UI_STRIP) {
        ui_render_strip(&model, top, pixels);
        const esp_err_t err = esp_lcd_panel_draw_bitmap(lcd, 0, top, UI_WIDTH,
                                                        top + UI_STRIP, pixels);
        if (err != ESP_OK) {
            return err;
        }
        if (xSemaphoreTake(transfer_done, pdMS_TO_TICKS(250)) != pdTRUE) {
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}

static esp_err_t draw_splash(void)
{
    for (int top = 0; top < UI_HEIGHT; top += UI_STRIP) {
        ui_render_splash(top, pixels);
        const esp_err_t err = esp_lcd_panel_draw_bitmap(lcd, 0, top, UI_WIDTH,
                                                        top + UI_STRIP, pixels);
        if (err != ESP_OK) {
            return err;
        }
        if (xSemaphoreTake(transfer_done, pdMS_TO_TICKS(250)) != pdTRUE) {
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}

static esp_err_t read_touch(uint8_t *sample, size_t size)
{
    const uint8_t first_register = 0x02;
    esp_err_t err = i2c_master_write_to_device(I2C_NUM_0, TOUCH_ADDRESS,
                                               &first_register, 1, pdMS_TO_TICKS(20));
    if (err != ESP_OK) {
        return err;
    }
    return i2c_master_read_from_device(I2C_NUM_0, TOUCH_ADDRESS, sample, size, pdMS_TO_TICKS(20));
}

static void notice(const char *text)
{
    snprintf(model.notice, sizeof(model.notice), "%s", text);
    model.notice_active = true;
    notice_until = esp_timer_get_time() + INT64_C(1500000);
}

static bool save(const settings_t *next, const settings_snapshot_t *original)
{
    const esp_err_t err = settings_save(next, original->revision);
    if (err == ESP_OK) {
        notice(original->persistent ? "已保存" : "仅本次有效");
    } else if (err == ESP_ERR_INVALID_STATE) {
        notice("设置已刷新");
    } else {
        notice("保存失败");
        ESP_LOGE(TAG, "settings: %s", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

static void apply_group(uint8_t group)
{
    const settings_snapshot_t saved = settings_get();
    const group_setting_t *setting = &saved.values.groups[group - 1];
    char text[32];
    if (setting->mode == GROUP_MODE_OFF) {
        snprintf(text, sizeof(text), "%c 组已关闭", (char)('A' + group - 1));
    } else {
        snprintf(text, sizeof(text), "%c 组 %s %s", (char)('A' + group - 1),
                 settings_mode_label(setting->mode),
                 settings_power_label(setting->mode == GROUP_MODE_MULTI ? saved.values.multi.level : setting->level));
    }
    rf_link_apply_group(group);
    notice(saved.persistent ? text : "仅本次有效");
}

static uint8_t adjust(int value, int minimum, int maximum)
{
    return (uint8_t)(value < minimum ? minimum : value > maximum ? maximum : value);
}

static void edit_multi(int action)
{
    const int step = action > 0 ? 1 : -1;
    const unsigned row = (unsigned)(action * step);
    multi_setting_t *draft = &model.multi_edit;
    if (row == 1) {
        draft->level = adjust(draft->level - 10 * step, MULTI_POWER_MIN, POWER_LIMIT);
    } else if (row == 3) {
        draft->hz = adjust(draft->hz + step, 1, MULTI_HZ_MAX);
    }
    const uint8_t maximum = settings_multi_max_count(draft->level, draft->hz);
    draft->count = adjust(draft->count + (row == 2 ? step : 0), 1, maximum);
}

static void dispatch(ui_event_t event)
{
    const settings_snapshot_t snapshot = settings_get();
    settings_t next = snapshot.values;
    switch (event.action) {
    case ACT_TEST:
        if (next.test_group && next.groups[next.test_group - 1].mode == GROUP_MODE_OFF) {
            notice("该组已关闭");
        } else if (model.rf.ready && !model.rf.burst_running && !model.rf.firing) {
            if (!rf_link_test(RF_SRC_UI, next.test_group)) notice("发射失败");
        } else {
            notice(model.rf.burst_running ? "连拍中" : model.rf.firing ? "发射中" : "射频未就绪");
        }
        break;
    case ACT_TEST_SCOPE_OPEN:
        back_page = PAGE_HOME;
        model.page = PAGE_TEST_SCOPE;
        break;
    case ACT_TEST_SCOPE_SET:
        next.test_group = (uint8_t)event.arg;
        if (save(&next, &snapshot)) {
            model.page = PAGE_HOME;
            back_page = PAGE_HOME;
        }
        break;
    case ACT_RECEIVER_OPEN:
        back_page = PAGE_GROUP;
        model.page = PAGE_RECEIVER;
        break;
    case ACT_RECEIVER_SET: {
        const uint8_t group = model.group + 1;
        if (settings_set_receiver(&next, group, event.arg) && save(&next, &snapshot)) {
            apply_group(group);
            model.page = PAGE_GROUP;
            back_page = PAGE_HOME;
        }
        break;
    }
    case ACT_MULTI_OPEN:
        if (!settings_can_multi(&next, model.group + 1)) {
            notice("仅一组可启用 Multi");
            break;
        }
        model.multi_edit = next.multi;
        back_page = PAGE_GROUP;
        model.page = PAGE_MULTI;
        break;
    case ACT_MULTI_STEP:
        edit_multi(event.arg);
        break;
    case ACT_MULTI_SAVE: {
        const uint8_t group = model.group + 1;
        if (!settings_can_multi(&next, group)) {
            notice("请核对灯型与组别");
            break;
        }
        next.multi = model.multi_edit;
        next.groups[group - 1].mode = GROUP_MODE_MULTI;
        if (save(&next, &snapshot)) {
            apply_group(group);
            model.page = PAGE_GROUP;
            back_page = PAGE_HOME;
        }
        break;
    }
    case ACT_BURST_OPEN:
        back_page = PAGE_HOME;
        model.burst_count = next.burst_count;
        model.burst_interval_ms = next.burst_interval_ms;
        model.page = PAGE_BURST;
        break;
    case ACT_BURST_START:
        if (settings_multi_group(&next)) {
            notice("Multi 已启用");
            break;
        }
        next.burst_count = model.burst_count;
        next.burst_interval_ms = model.burst_interval_ms;
        if (save(&next, &snapshot) && !rf_link_start_burst()) notice("发射失败");
        break;
    case ACT_BURST_STOP:
        rf_link_stop_burst();
        break;
    case ACT_BURST_MINUS:
        if (model.burst_count > 1) {
            model.burst_count--;
        }
        break;
    case ACT_BURST_PLUS:
        if (model.burst_count < 9) {
            model.burst_count++;
        }
        break;
    case ACT_BURST_INT_MINUS:
    case ACT_BURST_INT_PLUS: {
        static const uint16_t intervals[] = {200, 300, 500, 1000, 2000, 5000};
        int index = 0;
        for (int i = 0; i < (int)(sizeof(intervals) / sizeof(intervals[0])); ++i) {
            if (intervals[i] == model.burst_interval_ms) {
                index = i;
                break;
            }
        }
        index += event.action == ACT_BURST_INT_PLUS ? 1 : -1;
        if (index < 0) {
            index = 0;
        } else if (index >= (int)(sizeof(intervals) / sizeof(intervals[0]))) {
            index = (int)(sizeof(intervals) / sizeof(intervals[0])) - 1;
        }
        model.burst_interval_ms = intervals[index];
        break;
    }
    case ACT_SETTINGS_OPEN:
        back_page = PAGE_HOME;
        model.page = PAGE_SETTINGS;
        break;
    case ACT_CHANNEL_OPEN:
        back_page = event.arg ? PAGE_SETTINGS : PAGE_HOME;
        model.page = PAGE_CHANNEL;
        break;
    case ACT_BACK:
        model.page = back_page;
        back_page = PAGE_HOME;
        break;
    case ACT_GROUP_SELECT:
        model.group = (uint8_t)event.arg;
        back_page = PAGE_HOME;
        model.page = PAGE_GROUP;
        break;
    case ACT_MODE_M: {
        const uint8_t group = model.group + 1;
        next.groups[group - 1].mode = GROUP_MODE_M;
        if (save(&next, &snapshot)) apply_group(group);
        break;
    }
    case ACT_MODE_TTL: {
        const uint8_t group = model.group + 1;
        if (group > 3) {
            notice("D-F 仅支持手动");
            break;
        }
        next.groups[group - 1].mode = GROUP_MODE_TTL;
        if (save(&next, &snapshot)) apply_group(group);
        break;
    }
    case ACT_MODE_OFF: {
        const uint8_t group = model.group + 1;
        next.groups[group - 1].mode = GROUP_MODE_OFF;
        if (save(&next, &snapshot)) apply_group(group);
        break;
    }
    case ACT_LEVEL_SELECT: {
        static const uint8_t list[] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90};
        const uint8_t group = model.group + 1;
        if (event.arg >= 0 && event.arg < settings_power_limit(&next, group) / 10 + 1) {
            next.groups[group - 1].level = list[event.arg];
            if (save(&next, &snapshot)) {
                apply_group(group);
                model.page = PAGE_HOME;
                back_page = PAGE_HOME;
            }
        }
        break;
    }
    case ACT_SEQ_TOGGLE:
        next.full_sequence = next.full_sequence ? 0 : 1;
        save(&next, &snapshot);
        break;
    case ACT_ID_OPEN:
        back_page = PAGE_SETTINGS;
        model.id_entry = 0;
        model.id_digits = 0;
        model.page = PAGE_ID;
        break;
    case ACT_ID_DIGIT:
        if (model.id_digits < 2) {
            model.id_entry = (uint8_t)((model.id_entry % 100) * 10 + event.arg);
            model.id_digits++;
        }
        break;
    case ACT_ID_OFF:
        model.id_entry = 0;
        model.id_digits = 2;
        break;
    case ACT_ID_BACKSPACE:
        if (model.id_digits) {
            model.id_digits--;
            model.id_entry /= 10;
            if (!model.id_digits) {
                model.id_entry = 0;
            }
        }
        break;
    case ACT_ID_CONFIRM: {
        const uint8_t id = model.id_digits ? (uint8_t)(model.id_entry % 100) : next.radio_id;
        next.radio_id = id;
        if (save(&next, &snapshot)) {
            rf_link_set_id(id);
            rf_link_apply_all();
            model.page = PAGE_SETTINGS;
            notice(id ? "识别号已更新" : "识别号已关闭");
        }
        break;
    }
    case ACT_CH_MINUS:
    case ACT_CH_PLUS: {
        const int step = event.action == ACT_CH_PLUS ? 1 : -1;
        int channel = (int)next.channel + step;
        if (channel < 1) {
            channel = 32;
        } else if (channel > 32) {
            channel = 1;
        }
        next.channel = (uint8_t)channel;
        if (save(&next, &snapshot)) {
            rf_link_set_channel(next.channel);
            notice("频道已切换");
        }
        break;
    }
    case ACT_CH_SET:
        if (event.arg >= 1 && event.arg <= 32) {
            next.channel = (uint8_t)event.arg;
            if (save(&next, &snapshot)) {
                rf_link_set_channel(next.channel);
                notice("频道已切换");
            }
        }
        break;
    case ACT_HS_TOGGLE:
        next.hotshoe = next.hotshoe ? 0 : 1;
        if (save(&next, &snapshot)) hotshoe_set_enabled(next.hotshoe != 0);
        break;
    case ACT_GAP_CYCLE:
        next.sync_gap_ms = next.sync_gap_ms == 1 ? 5 : next.sync_gap_ms == 5 ? 20 : 1;
        save(&next, &snapshot);
        break;
    case ACT_BRIGHTNESS_CYCLE:
        next.brightness = next.brightness == 2 ? 1 : next.brightness == 1 ? 0 : 2;
        if (save(&next, &snapshot)) board_ui_set_brightness(next.brightness);
        break;
    case ACT_BOOT_POWER_TOGGLE:
        next.boot_apply_power = next.boot_apply_power ? 0 : 1;
        save(&next, &snapshot);
        break;
    case ACT_RESET_OPEN:
        back_page = PAGE_SETTINGS;
        model.page = PAGE_RESET;
        break;
    case ACT_RESET_CONFIRM:
        settings_defaults(&next);
        if (!save(&next, &snapshot)) break;
        rf_link_set_channel(next.channel);
        hotshoe_set_enabled(next.hotshoe != 0);
        board_ui_set_brightness(next.brightness);
        rf_link_apply_all();
        model.page = PAGE_HOME;
        notice("已恢复默认");
        break;
    default:
        break;
    }
}

typedef struct {
    int start_x, start_y, x, y;
    bool active;
    bool canceled;
} touch_gesture_t;

static bool handle_touch(touch_gesture_t *gesture)
{
    uint8_t sample[5];
    if (!touch_enabled || read_touch(sample, sizeof(sample)) != ESP_OK) {
        if (gesture->active) gesture->canceled = true;
        return false;
    }
    const unsigned points = sample[0] & 0x0f;
    if (points > 1) {
        gesture->canceled = true;
        return false;
    }
    if (points == 1) {
        gesture->x = (sample[1] & 0x0f) * 256 + sample[2];
        gesture->y = (sample[3] & 0x0f) * 256 + sample[4];
        if (!gesture->active) {
            gesture->start_x = gesture->x;
            gesture->start_y = gesture->y;
            gesture->active = true;
        }
        last_touch_us = esp_timer_get_time();
        if (dimmed) {
            dimmed = false;
            backlight_apply(base_brightness, false);
        }
        return false;
    }
    const ui_event_t event = gesture->active && !gesture->canceled ?
        ui_view_gesture(&model, gesture->start_x, gesture->start_y, gesture->x, gesture->y) :
        (ui_event_t){ACT_NONE, 0};
    gesture->active = false;
    gesture->canceled = false;
    if (event.action != ACT_NONE) {
        ESP_LOGI(TAG, "touch %d,%d -> %d,%d action %d", gesture->start_x, gesture->start_y,
                 gesture->x, gesture->y, (int)event.action);
        dispatch(event);
        return true;
    }
    return false;
}

static void ui_task(void *arg)
{
    (void)arg;
    touch_gesture_t gesture = {0};
    uint32_t last_revision = 0;
    uint32_t last_fires = UINT32_MAX;
    bool last_ready = false;
    bool last_failed = true;
    bool last_burst = false;
    bool last_notice = false;
    bool last_firing = false;
    bool last_busy = false;
    bool first_frame = true;
    ui_page_t last_page = PAGE_RESET;

    last_touch_us = esp_timer_get_time();
    model.page = PAGE_HOME;
    model.burst_count = settings_get().values.burst_count;
    model.burst_interval_ms = settings_get().values.burst_interval_ms;

    for (;;) {
        model.now_us = esp_timer_get_time();
        const settings_snapshot_t snapshot = settings_get();
        model.settings = snapshot.values;
        model.rf = rf_link_status();
        const bool touched = handle_touch(&gesture);

        if (model.notice_active && model.now_us >= notice_until) {
            model.notice_active = false;
        }
        if (!dimmed && model.now_us - last_touch_us > IDLE_DIM_US) {
            dimmed = true;
            backlight_apply(base_brightness, true);
        }

        const bool firing = model.rf.fires && model.now_us - model.rf.last_fire_us < 700000;
        const bool changed = touched || snapshot.revision != last_revision ||
            model.page != last_page || model.rf.fires != last_fires ||
            model.rf.ready != last_ready || model.rf.failed != last_failed ||
            model.rf.burst_running != last_burst || model.notice_active != last_notice ||
            firing != last_firing || model.rf.firing != last_busy;
        if (changed) {
            if (draw() != ESP_OK) {
                ESP_LOGE(TAG, "LCD transfer failed");
            } else if (first_frame) {
                ESP_LOGI(TAG, "first UI frame sent (home screen)");
                first_frame = false;
            }
            last_revision = snapshot.revision;
            last_page = model.page;
            last_fires = model.rf.fires;
            last_ready = model.rf.ready;
            last_failed = model.rf.failed;
            last_burst = model.rf.burst_running;
            last_notice = model.notice_active;
            last_firing = firing;
            last_busy = model.rf.firing;
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}

esp_err_t board_ui_start(void)
{
    const settings_snapshot_t snapshot = settings_get();
    base_brightness = snapshot.values.brightness;

    transfer_done = xSemaphoreCreateBinary();
    if (!transfer_done) {
        return ESP_ERR_NO_MEM;
    }
    /* Keep the 7.7 KiB frame buffer off the static DRAM image: the private
     * PHY reserves the 0x3fca0000 RF bank and static data must end below it. */
    pixels = heap_caps_malloc(UI_WIDTH * UI_STRIP * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!pixels) {
        return ESP_ERR_NO_MEM;
    }

    ESP_RETURN_ON_ERROR(backlight_init(base_brightness), TAG, "backlight");

    const spi_bus_config_t bus = {
        .sclk_io_num = LCD_SCLK,
        .mosi_io_num = LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = UI_WIDTH * UI_STRIP * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI init");

    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = LCD_CS,
        .dc_gpio_num = LCD_DC,
        .spi_mode = 0,
        .pclk_hz = 20000000,
        .trans_queue_depth = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = lcd_done,
        .user_ctx = transfer_done,
    };
    esp_lcd_panel_io_handle_t io;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io),
                        TAG, "LCD I/O init");
    const esp_lcd_panel_dev_config_t panel = {
        .reset_gpio_num = -1,
#if ESP_IDF_VERSION_MAJOR >= 6
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
#else
        .rgb_endian = LCD_RGB_ENDIAN_RGB,
#endif
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io, &panel, &lcd), TAG, "ST7789 init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(lcd), TAG, "reset LCD");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(lcd), TAG, "initialize LCD");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(lcd, true), TAG, "set LCD polarity");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(lcd, true), TAG, "enable display");

    /* Turn the backlight on only after the panel is initialised, then show a
     * splash immediately so the screen is never dark at boot. */
    backlight_apply(base_brightness, false);
    ESP_LOGI(TAG, "ST7789 ready, backlight on");
    if (draw_splash() != ESP_OK) {
        ESP_LOGW(TAG, "splash transfer failed");
    }

    const i2c_config_t touch = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = TOUCH_SDA,
        .scl_io_num = TOUCH_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    esp_err_t err = i2c_param_config(I2C_NUM_0, &touch);
    if (err == ESP_OK) {
        err = i2c_driver_install(I2C_NUM_0, touch.mode, 0, 0, 0);
    }
    touch_enabled = err == ESP_OK;
    if (touch_enabled) {
        uint8_t sample[5];
        err = read_touch(sample, sizeof(sample));
    }
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "FT6336 responded at 0x38");
    } else {
        ESP_LOGW(TAG, "Touch probe: %s", esp_err_to_name(err));
    }

    return xTaskCreate(ui_task, "board UI", 5120, NULL, 3, NULL) == pdPASS
           ? ESP_OK : ESP_ERR_NO_MEM;
}

void board_ui_set_brightness(uint8_t level)
{
    base_brightness = level;
    dimmed = false;
    backlight_apply(level, false);
}
