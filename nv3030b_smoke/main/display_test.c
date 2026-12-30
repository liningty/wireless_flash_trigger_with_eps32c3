// NV3030B panel initialization values adapted from XT60 Power Meter Firmware.
// Copyright (c) 2026 zeruns. See ../LICENSE for the MIT license.
#include <stdint.h>

#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_commands.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

enum {
    LCD_CS = 11, LCD_SCK = 12, LCD_D0 = 14, LCD_D1 = 13,
    LCD_D2 = 15, LCD_D3 = 16,
    TOUCH_SDA = 1, TOUCH_SCL = 2, TOUCH_ADDR = 0x15,
    LCD_WIDTH = 240, LCD_HEIGHT = 284, ROWS_PER_TRANSFER = 4,
    REFERENCE_ROWS = 300 / 16, REFERENCE_WINDOWS = 16,
    LCD_CLOCK_HZ = 2 * 1000 * 1000,
};

static const char *TAG = "nv3030b_test";
static DMA_ATTR uint8_t pixels[LCD_WIDTH * REFERENCE_ROWS * 2];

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

static bool color_done(esp_lcd_panel_io_handle_t io,
                       esp_lcd_panel_io_event_data_t *event, void *context)
{
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(context, &wake);
    return wake == pdTRUE;
}

static void write_command(esp_lcd_panel_io_handle_t io, uint8_t command,
                          const void *data, size_t size)
{
    const int frame = (0x02 << 24) | (command << 8);
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, frame, data, size));
}

static void draw_pixels(esp_lcd_panel_io_handle_t io, SemaphoreHandle_t done,
                        int x, int y, int width, int height)
{
    const int right = x + width - 1;
    const int bottom = y + height - 1;
    const uint8_t columns[] = {x >> 8, x & 0xFF, right >> 8, right & 0xFF};
    const uint8_t rows[] = {y >> 8, y & 0xFF, bottom >> 8, bottom & 0xFF};
    write_command(io, LCD_CMD_CASET, columns, sizeof(columns));
    write_command(io, LCD_CMD_RASET, rows, sizeof(rows));
    const int frame = (0x32 << 24) | (LCD_CMD_RAMWR << 8);
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(io, frame, pixels, width * height * 2));
    ESP_ERROR_CHECK(xSemaphoreTake(done, pdMS_TO_TICKS(500)) == pdTRUE
                    ? ESP_OK : ESP_ERR_TIMEOUT);
}

#ifndef NV3030B_REFERENCE_LOOP
static void draw_bars(esp_lcd_panel_io_handle_t io, SemaphoreHandle_t done)
{
    const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000};
    for (int y = 0; y < LCD_HEIGHT; y += ROWS_PER_TRANSFER) {
        const uint16_t color = colors[y * 5 / LCD_HEIGHT];
        for (size_t i = 0; i < LCD_WIDTH * ROWS_PER_TRANSFER * 2; i += 2) {
            pixels[i] = color >> 8;
            pixels[i + 1] = color & 0xFF;
        }
        draw_pixels(io, done, 0, y, LCD_WIDTH, ROWS_PER_TRANSFER);
    }
}

static void draw_touch_marker(esp_lcd_panel_io_handle_t io, SemaphoreHandle_t done,
                              int x, int y)
{
    enum { RADIUS = 5 };
    const int left = x < RADIUS ? 0 : x - RADIUS;
    const int top = y < RADIUS ? 0 : y - RADIUS;
    const int right = x + RADIUS < LCD_WIDTH ? x + RADIUS : LCD_WIDTH - 1;
    const int bottom = y + RADIUS < LCD_HEIGHT ? y + RADIUS : LCD_HEIGHT - 1;
    size_t i = 0;
    for (int row = top; row <= bottom; ++row) {
        for (int col = left; col <= right; ++col) {
            const bool edge = row == top || row == bottom || col == left || col == right;
            const uint8_t shade = edge ? 0x00 : 0xFF;
            pixels[i++] = shade;
            pixels[i++] = shade;
        }
    }
    draw_pixels(io, done, left, top, right - left + 1, bottom - top + 1);
}

static void test_touch(esp_lcd_panel_io_handle_t io, SemaphoreHandle_t done)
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
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = TOUCH_ADDR,
        .scl_speed_hz = 100000,
    };
    i2c_master_dev_handle_t device;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &device_config, &device));
    ESP_LOGI(TAG, "Touch test ready (SDA=%d, SCL=%d, address=0x%02X)",
             TOUCH_SDA, TOUCH_SCL, TOUCH_ADDR);

    const uint8_t reg = 0;
    int previous_x = -1;
    int previous_y = -1;
    unsigned polls = 0;
    unsigned successful_reads = 0;
    bool pressed = false;
    for (;;) {
        uint8_t sample[8];
        const esp_err_t err = i2c_master_transmit_receive(device, &reg, 1, sample, sizeof(sample), 20);
        if (err == ESP_OK) {
            ++successful_reads;
            // TK018F3716 reports the event in register 0x03 and X/Y in 0x03–0x06.
            const unsigned event = sample[3] >> 6;
            const int x = ((sample[3] & 0x0F) << 8) | sample[4];
            const int y = ((sample[5] & 0x0F) << 8) | sample[6];
            const bool down = event == 2 || (event == 0 && (sample[2] & 0x0F) == 1);
            if (down && x < LCD_WIDTH && y < LCD_HEIGHT) {
                if (!pressed || x != previous_x || y != previous_y) {
                    draw_touch_marker(io, done, x, y);
                    ESP_LOGI(TAG, "Touch %s x=%d y=%d (event=%u, fingers=%u)",
                             pressed ? "move" : "down", x, y, event, sample[2] & 0x0F);
                    previous_x = x;
                    previous_y = y;
                }
                pressed = true;
            } else if (pressed) {
                ESP_LOGI(TAG, "Touch up");
                pressed = false;
            }
        }
        if (++polls == 200) {
            ESP_LOGI(TAG, "Touch register reads: %u/%u succeeded, last=%s",
                     successful_reads, polls, esp_err_to_name(err));
            polls = 0;
            successful_reads = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

#endif

static esp_lcd_panel_io_handle_t open_panel(SemaphoreHandle_t done, unsigned clock_hz)
{
    const esp_lcd_panel_io_spi_config_t config = {
        .cs_gpio_num = LCD_CS,
        .dc_gpio_num = -1,
        .spi_mode = 3,
        .pclk_hz = clock_hz,
        .trans_queue_depth = 10,
        .on_color_trans_done = color_done,
        .user_ctx = done,
        .lcd_cmd_bits = 32,
        .lcd_param_bits = 8,
        .flags.quad_mode = true,
    };
    esp_lcd_panel_io_handle_t io;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &config, &io));

    // This wiring has no LCD reset line, so use the controller's software reset.
    vTaskDelay(pdMS_TO_TICKS(150));
    write_command(io, LCD_CMD_SWRESET, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(150));
    for (size_t i = 0; i < sizeof(init_commands) / sizeof(init_commands[0]); ++i) {
        const struct lcd_init_command *step = &init_commands[i];
        write_command(io, step->command, step->data, step->size);
        if (step->delay_ms) {
            vTaskDelay(pdMS_TO_TICKS(step->delay_ms));
        }
    }
    return io;
}

void app_main(void)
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
        .max_transfer_sz = sizeof(pixels),
        .flags = SPICOMMON_BUSFLAG_QUAD,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(done ? ESP_OK : ESP_ERR_NO_MEM);

#ifdef NV3030B_REFERENCE_LOOP
    static const unsigned clocks[] = {20000000, LCD_CLOCK_HZ};
    static const uint16_t colors[][2] = {{0xF800, 0x07E0}, {0x0000, 0xFFFF}};
    for (unsigned phase = 0;; phase = (phase + 1) % 2) {
        esp_lcd_panel_io_handle_t io = open_panel(done, clocks[phase]);
        for (unsigned frame = 0; frame < 12; ++frame) {
            const uint16_t color = colors[phase][frame % 2];
            for (size_t i = 0; i < sizeof(pixels); i += 2) {
                pixels[i] = color >> 8;
                pixels[i + 1] = color & 0xFF;
            }
            for (int window = 0; window < REFERENCE_WINDOWS; ++window) {
                draw_pixels(io, done, 0, window * REFERENCE_ROWS, LCD_WIDTH, REFERENCE_ROWS);
            }
            ESP_LOGI(TAG, "Reference %u MHz frame=%u color=%04X",
                     clocks[phase] / 1000000, frame, (unsigned)color);
            vTaskDelay(pdMS_TO_TICKS(950));
        }
        ESP_ERROR_CHECK(esp_lcd_panel_io_del(io));
    }
#else
    esp_lcd_panel_io_handle_t io = open_panel(done, LCD_CLOCK_HZ);
    draw_bars(io, done);
    ESP_LOGI(TAG, "QSPI color-bar transfer complete (%dx%d, %d MHz)",
             LCD_WIDTH, LCD_HEIGHT, LCD_CLOCK_HZ / 1000000);
    test_touch(io, done);
#endif
}
