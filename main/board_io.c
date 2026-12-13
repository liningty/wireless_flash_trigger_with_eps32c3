#include "board_io.h"

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

enum {
    LCD_SCLK = 3, LCD_MOSI = 5, LCD_CS = 4, LCD_DC = 6, LCD_BACKLIGHT = 2,
    TOUCH_SDA = 0, TOUCH_SCL = 1, TOUCH_ADDRESS = 0x38,
};

#define TAG "board"

enum { STRIP_BYTES = BOARD_WIDTH * BOARD_STRIP * sizeof(uint16_t) };
static uint16_t *pixels;
static esp_lcd_panel_handle_t lcd;
static SemaphoreHandle_t transfer_done;
static bool touch_enabled;

static bool lcd_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *arg)
{
    (void)io;
    (void)event;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(arg, &woken);
    return woken == pdTRUE;
}

esp_err_t board_io_draw(board_io_renderer_t render, const void *state)
{
    for (int top = 0; top < BOARD_HEIGHT; top += BOARD_STRIP) {
        render(state, top, pixels);
        esp_err_t err = esp_lcd_panel_draw_bitmap(lcd, 0, top, BOARD_WIDTH,
                                                    top + BOARD_STRIP, pixels);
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
    // FT6336 uses a register pointer; use a STOP between address write and read.
    const uint8_t first_register = 0x02;
    esp_err_t err = i2c_master_write_to_device(I2C_NUM_0, TOUCH_ADDRESS,
                                              &first_register, 1, pdMS_TO_TICKS(20));
    if (err != ESP_OK) {
        return err;
    }
    return i2c_master_read_from_device(I2C_NUM_0, TOUCH_ADDRESS, sample, size, pdMS_TO_TICKS(20));
}

esp_err_t board_io_touch(board_touch_t *touch)
{
    if (!touch_enabled) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t sample[5];
    const esp_err_t err = read_touch(sample, sizeof(sample));
    if (err == ESP_OK) {
        touch->points = sample[0] & 0x0f;
        touch->x = (sample[1] & 0x0f) * 256 + sample[2];
        touch->y = (sample[3] & 0x0f) * 256 + sample[4];
    }
    return err;
}

esp_err_t board_io_init(void)
{
    transfer_done = xSemaphoreCreateBinary();
    if (!transfer_done) {
        return ESP_ERR_NO_MEM;
    }

    const spi_bus_config_t bus = {
        .sclk_io_num = LCD_SCLK,
        .mosi_io_num = LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = STRIP_BYTES,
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
        .rgb_endian = LCD_RGB_ENDIAN_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io, &panel, &lcd), TAG, "ST7789 init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(lcd), TAG, "reset LCD");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(lcd), TAG, "initialize LCD");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(lcd, true), TAG, "set LCD polarity");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(lcd, true), TAG, "enable display");
    ESP_RETURN_ON_ERROR(gpio_set_direction(LCD_BACKLIGHT, GPIO_MODE_OUTPUT), TAG, "backlight direction");
    ESP_RETURN_ON_ERROR(gpio_set_level(LCD_BACKLIGHT, 0), TAG, "enable backlight");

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
        ESP_LOGW(TAG, "Touch startup probe: %s", esp_err_to_name(err));
    }

    pixels = heap_caps_malloc(STRIP_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    return pixels ? ESP_OK : ESP_ERR_NO_MEM;
}
