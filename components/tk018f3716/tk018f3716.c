// Panel initialization values adapted from XT60 Power Meter Firmware.
// Copyright (c) 2026 zeruns, under the MIT license.
#include "tk018f3716.h"


#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_commands.h"
#include "esp_lcd_panel_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

enum {
    LCD_CS = 11, LCD_SCK = 12, LCD_D0 = 14, LCD_D1 = 13,
    LCD_D2 = 15, LCD_D3 = 16,
    TOUCH_SDA = 1, TOUCH_SCL = 2, TOUCH_ADDR = 0x15,
    LCD_CLOCK_HZ = 2 * 1000 * 1000,
};

static const char *TAG = "tk018";
static esp_lcd_panel_io_handle_t lcd;
static SemaphoreHandle_t color_done;
static i2c_master_dev_handle_t touch;
static DMA_ATTR uint16_t draw_buffer[TK018_SCAN_WIDTH * TK018_MAX_ROWS];
struct lcd_init_command {
    uint8_t command;
    const uint8_t *data;
    size_t size;
    uint16_t delay_ms;
};
static const struct lcd_init_command init_commands[] = {
    { 0xFF, (const uint8_t[]){ 0x20, 0x10, 0x00 }, 3, 0 },
    { 0x36, (const uint8_t[]){ 0x00 }, 1, 0 },
    { 0x3A, (const uint8_t[]){ 0x55 }, 1, 0 },
    { 0xFF, (const uint8_t[]){ 0x20, 0x10, 0x10 }, 3, 0 },
    { 0x0C, (const uint8_t[]){ 0x11 }, 1, 0 },
    { 0x10, (const uint8_t[]){ 0x02 }, 1, 0 },
    { 0x11, (const uint8_t[]){ 0x11 }, 1, 0 },
    { 0x15, (const uint8_t[]){ 0x42 }, 1, 0 },
    { 0x16, (const uint8_t[]){ 0x11 }, 1, 0 },
    { 0x1A, (const uint8_t[]){ 0x02 }, 1, 0 },
    { 0x11, NULL, 0, 10 },
    { 0xFD, (const uint8_t[]){ 0x06, 0x08 }, 2, 0 },
    { 0x61, (const uint8_t[]){ 0x07, 0x04 }, 2, 0 },
    { 0x62, (const uint8_t[]){ 0x00, 0x44, 0x45 }, 3, 0 },
    { 0x63, (const uint8_t[]){ 0x41, 0x07, 0x12, 0x12 }, 4, 0 },
    { 0x64, (const uint8_t[]){ 0x37 }, 1, 0 },
    { 0x65, (const uint8_t[]){ 0x09, 0x10, 0x21 }, 3, 0 },
    { 0x66, (const uint8_t[]){ 0x09, 0x10, 0x21 }, 3, 0 },
    { 0x67, (const uint8_t[]){ 0x20, 0x40 }, 2, 0 },
    { 0x68, (const uint8_t[]){ 0x90, 0x4C, 0x7C, 0x66 }, 4, 0 },
    { 0xB1, (const uint8_t[]){ 0x0F, 0x02, 0x01 }, 3, 0 },
    { 0xB4, (const uint8_t[]){ 0x01 }, 1, 0 },
    { 0xB5, (const uint8_t[]){ 0x02, 0x02, 0x0A, 0x14 }, 4, 0 },
    { 0xB6, (const uint8_t[]){ 0x04, 0x01, 0x9F, 0x00, 0x02 }, 5, 0 },
    { 0xDF, (const uint8_t[]){ 0x11 }, 1, 0 },
    { 0xE2, (const uint8_t[]){ 0x13, 0x00, 0x00, 0x30, 0x33, 0x3F }, 6, 0 },
    { 0xE5, (const uint8_t[]){ 0x3F, 0x33, 0x30, 0x00, 0x00, 0x13 }, 6, 0 },
    { 0xE1, (const uint8_t[]){ 0x00, 0x57 }, 2, 0 },
    { 0xE4, (const uint8_t[]){ 0x58, 0x00 }, 2, 0 },
    { 0xE0, (const uint8_t[]){ 0x01, 0x03, 0x0E, 0x0E, 0x0C, 0x15, 0x19 }, 7, 0 },
    { 0xE3, (const uint8_t[]){ 0x1A, 0x16, 0x0C, 0x0F, 0x0E, 0x0D, 0x02, 0x01 }, 8, 0 },
    { 0xE6, (const uint8_t[]){ 0x00, 0xFF }, 2, 0 },
    { 0xE7, (const uint8_t[]){ 0x01, 0x04, 0x03, 0x03, 0x00, 0x12 }, 6, 0 },
    { 0xE8, (const uint8_t[]){ 0x00, 0x70, 0x00 }, 3, 0 },
    { 0xEC, (const uint8_t[]){ 0x52 }, 1, 0 },
    { 0xF1, (const uint8_t[]){ 0x01, 0x01, 0x02 }, 3, 0 },
    { 0xF6, (const uint8_t[]){ 0x09, 0x10, 0x00, 0x00 }, 4, 0 },
    { 0xFD, (const uint8_t[]){ 0xFA, 0xFC }, 2, 0 },
    { 0x3A, (const uint8_t[]){ 0x05 }, 1, 0 },
    { 0x36, (const uint8_t[]){ 0x08 }, 1, 0 },
    { 0x35, (const uint8_t[]){ 0x00 }, 1, 0 },
    { 0x21, NULL, 0, 1 },
    { 0x3A, (const uint8_t[]){ 0x55 }, 1, 0 },
    { 0x36, (const uint8_t[]){ 0x08 }, 1, 0 },
    { 0x11, NULL, 0, 120 },
    { 0x29, NULL, 0, 0 },
};

static esp_err_t write_command(uint8_t command, const void *data, size_t size)
{
    return esp_lcd_panel_io_tx_param(lcd, (0x02 << 24) | (command << 8), data, size);
}

static bool on_color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *context)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(context, &woken);
    return woken == pdTRUE;
}

esp_err_t tk018_display_init(void)
{
    const spi_bus_config_t bus = {
        .sclk_io_num = LCD_SCK,
        .data0_io_num = LCD_D0,
        .data1_io_num = LCD_D1,
        .data2_io_num = LCD_D2,
        .data3_io_num = LCD_D3,
        .data4_io_num = -1,
        .data5_io_num = -1,
        .data6_io_num = -1,
        .data7_io_num = -1,
        .max_transfer_sz = sizeof(draw_buffer),
        .flags = SPICOMMON_BUSFLAG_QUAD,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI");
    color_done = xSemaphoreCreateBinary();
    ESP_RETURN_ON_FALSE(color_done, ESP_ERR_NO_MEM, TAG, "allocate DMA completion");
    const esp_lcd_panel_io_spi_config_t config = {
        .cs_gpio_num = LCD_CS,
        .dc_gpio_num = -1,
        .spi_mode = 3,
        .pclk_hz = LCD_CLOCK_HZ,
        .trans_queue_depth = 10,
        .on_color_trans_done = on_color_done,
        .user_ctx = color_done,
        .lcd_cmd_bits = 32,
        .lcd_param_bits = 8,
        .cs_ena_pretrans = 2,
        .cs_ena_posttrans = 2,
        .flags.quad_mode = true,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(SPI2_HOST, &config, &lcd), TAG, "SPI panel");
    // The prototype connects the display through jumper wires. Use a lower pad
    // drive strength to reduce ringing without changing the pixel clock.
    static const gpio_num_t qspi_pins[] = {LCD_CS, LCD_SCK, LCD_D0, LCD_D1, LCD_D2, LCD_D3};
    for (size_t i = 0; i < sizeof(qspi_pins) / sizeof(qspi_pins[0]); ++i) {
        ESP_RETURN_ON_ERROR(gpio_set_drive_capability(qspi_pins[i], GPIO_DRIVE_CAP_1),
                            TAG, "set QSPI GPIO drive");
    }
    vTaskDelay(pdMS_TO_TICKS(150));
    ESP_RETURN_ON_ERROR(write_command(LCD_CMD_SWRESET, NULL, 0), TAG, "software reset");
    vTaskDelay(pdMS_TO_TICKS(150));
    for (size_t i = 0; i < sizeof(init_commands) / sizeof(init_commands[0]); ++i) {
        const struct lcd_init_command *step = &init_commands[i];
        ESP_RETURN_ON_ERROR(write_command(step->command, step->data, step->size), TAG, "panel init");
        if (step->delay_ms) vTaskDelay(pdMS_TO_TICKS(step->delay_ms));
    }
    return ESP_OK;
}

esp_err_t tk018_draw(int x, int y, int width, int height, const void *rgb565_be)
{
    if (!lcd) return ESP_ERR_INVALID_STATE;
    if (!rgb565_be || width <= 0 || width > TK018_SCAN_WIDTH || height <= 0 ||
        height > TK018_MAX_ROWS || x < 0 || y < 0 || x > TK018_SCAN_WIDTH - width ||
        y > TK018_SCAN_HEIGHT - height) return ESP_ERR_INVALID_ARG;
    const int right = x + width - 1, bottom = y + height - 1;
    const uint8_t columns[] = {x >> 8, x & 0xFF, right >> 8, right & 0xFF};
    const uint8_t rows[] = {y >> 8, y & 0xFF, bottom >> 8, bottom & 0xFF};
    const size_t length = (size_t)width * height * 2;
    ESP_RETURN_ON_ERROR(write_command(LCD_CMD_CASET, columns, sizeof(columns)), TAG, "column range");
    ESP_RETURN_ON_ERROR(write_command(LCD_CMD_RASET, rows, sizeof(rows)), TAG, "row range");
    const int command = (0x32 << 24) | (LCD_CMD_RAMWR << 8);
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_color(lcd, command, rgb565_be, length), TAG, "DMA write");
    xSemaphoreTake(color_done, portMAX_DELAY);
    return ESP_OK;
}

uint16_t *tk018_draw_buffer(void)
{
    return draw_buffer;
}

esp_err_t tk018_touch_init(void)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = TOUCH_SDA,
        .scl_io_num = TOUCH_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "touch bus");
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = TOUCH_ADDR,
        .scl_speed_hz = 100000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &device_config, &touch);
    if (err != ESP_OK) i2c_del_master_bus(bus);
    return err;
}

esp_err_t tk018_touch_read(tk018_touch_t *point)
{
    if (!point || !touch) return ESP_ERR_INVALID_ARG;
    const uint8_t reg = 0;
    uint8_t sample[8];
    const esp_err_t err = i2c_master_transmit_receive(touch, &reg, 1, sample, sizeof(sample), 20);
    if (err != ESP_OK) return err;
    const unsigned event = sample[3] >> 6;
    const unsigned fingers = sample[2] & 0x0F;
    const int x = ((sample[3] & 0x0F) << 8) | sample[4];
    const int y = ((sample[5] & 0x0F) << 8) | sample[6];
    *point = (tk018_touch_t){
        .x = x, .y = y,
        .down = fingers == 1 && (event == 2 || event == 0) &&
                x < TK018_WIDTH && y < TK018_HEIGHT,
    };
    return ESP_OK;
}
