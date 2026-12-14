#include "speaker.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "es8311.h"
#include "esp_check.h"
#include "esp_efuse.h"
#include "esp_efuse_table.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define TAG "speaker"

enum {
    SAMPLE_RATE = 16000,
    CLOCK_MULTIPLE = 384,
    SHORT_MS = 60,
    LONG_MS = 200,
    GAP_MS = 80,
    RAMP_MS = 5,
    SHORT_FRAMES = SAMPLE_RATE * SHORT_MS / 1000,
    LONG_FRAMES = SAMPLE_RATE * LONG_MS / 1000,
    SHORT_BYTES = SHORT_FRAMES * 2 * sizeof(int16_t),
    LONG_BYTES = LONG_FRAMES * 2 * sizeof(int16_t),
    RAMP_FRAMES = SAMPLE_RATE * RAMP_MS / 1000,
    AMP_ENABLE = GPIO_NUM_13,
};

typedef struct {
    uint8_t beeps;
    bool long_tone;
} pattern_t;

static int16_t *short_tone;
static int16_t *long_tone;
static QueueHandle_t patterns;

static void make_tone(int16_t *buffer, int frames)
{
    /* 1 kHz at 16 kHz. The ramps prevent sharp edges at either end. */
    static const int16_t sine[] = {
        0, 2487, 4596, 6005, 6500, 6005, 4596, 2487,
        0, -2487, -4596, -6005, -6500, -6005, -4596, -2487,
    };
    for (int index = 0; index < frames; ++index) {
        int ramp = frames - 1 - index;
        if (ramp > index) {
            ramp = index;
        }
        if (ramp > RAMP_FRAMES) {
            ramp = RAMP_FRAMES;
        }
        const int16_t value = sine[index % 16] * ramp / RAMP_FRAMES;
        buffer[index * 2] = value;
        buffer[index * 2 + 1] = value;
    }
}

static void play_task(void *arg)
{
    i2s_chan_handle_t tx = arg;
    pattern_t pattern;
    for (;;) {
        if (xQueueReceive(patterns, &pattern, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (pattern.long_tone) {
            size_t written = 0;
            const esp_err_t err = i2s_channel_write(tx, long_tone, LONG_BYTES, &written, 400);
            if (err != ESP_OK || written != LONG_BYTES) {
                ESP_LOGW(TAG, "long tone incomplete: %s (%u)", esp_err_to_name(err), (unsigned)written);
            }
            continue;
        }
        for (uint8_t index = 0; index < pattern.beeps; ++index) {
            size_t written = 0;
            const esp_err_t err = i2s_channel_write(tx, short_tone, SHORT_BYTES, &written, 300);
            if (err != ESP_OK || written != SHORT_BYTES) {
                ESP_LOGW(TAG, "tone %u incomplete: %s (%u)", (unsigned)index + 1,
                         esp_err_to_name(err), (unsigned)written);
                break;
            }
            if (index + 1 < pattern.beeps) {
                vTaskDelay(pdMS_TO_TICKS(GAP_MS));
            }
        }
    }
}

static esp_err_t start_codec(void)
{
    es8311_handle_t codec = es8311_create(I2C_NUM_0, ES8311_ADDRRES_0);
    if (!codec) {
        return ESP_ERR_NO_MEM;
    }
    const es8311_clock_config_t clock = {
        .mclk_from_mclk_pin = true,
        .mclk_frequency = SAMPLE_RATE * CLOCK_MULTIPLE,
        .sample_frequency = SAMPLE_RATE,
    };
    esp_err_t result = es8311_init(codec, &clock, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16);
    if (result == ESP_OK) {
        result = es8311_voice_volume_set(codec, 76, NULL);
    }
    es8311_delete(codec);
    return result;
}

esp_err_t speaker_start(void)
{
    if (!esp_efuse_read_field_bit(ESP_EFUSE_VDD_SPI_AS_GPIO)) {
        ESP_LOGW(TAG, "GPIO11 is VDD_SPI; onboard speaker unavailable");
        return ESP_ERR_NOT_SUPPORTED;
    }
    ESP_RETURN_ON_ERROR(gpio_set_level(AMP_ENABLE, 0), TAG, "amp off");
    ESP_RETURN_ON_ERROR(gpio_set_direction(AMP_ENABLE, GPIO_MODE_OUTPUT), TAG, "amp output");

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.auto_clear = true;
    channel.dma_desc_num = 4;
    channel.dma_frame_num = 64;
    i2s_chan_handle_t tx;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &tx, NULL), TAG, "allocate I2S TX");

    const i2s_std_config_t config = {
        .clk_cfg = {
            .sample_rate_hz = SAMPLE_RATE,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_384,
        },
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = GPIO_NUM_10,
            .bclk = GPIO_NUM_8,
            .ws = GPIO_NUM_12,
            .dout = GPIO_NUM_11,
            .din = I2S_GPIO_UNUSED,
        },
    };
    esp_err_t result = i2s_channel_init_std_mode(tx, &config);
    if (result != ESP_OK) {
        i2s_del_channel(tx);
        return result;
    }
    result = i2s_channel_enable(tx);
    if (result != ESP_OK) {
        i2s_del_channel(tx);
        return result;
    }
    result = start_codec();
    if (result == ESP_OK) {
        short_tone = malloc(SHORT_BYTES);
        long_tone = malloc(LONG_BYTES);
        patterns = xQueueCreate(8, sizeof(pattern_t));
        if (!short_tone || !long_tone || !patterns) {
            result = ESP_ERR_NO_MEM;
        }
    }
    if (result == ESP_OK) {
        make_tone(short_tone, SHORT_FRAMES);
        make_tone(long_tone, LONG_FRAMES);
        if (xTaskCreate(play_task, "speaker", 3072, tx, 4, NULL) != pdPASS) {
            result = ESP_ERR_NO_MEM;
        }
    }
    if (result == ESP_OK) {
        ESP_RETURN_ON_ERROR(gpio_set_level(AMP_ENABLE, 1), TAG, "amp on");
        ESP_LOGI(TAG, "ES8311 ready: %u ms beeps, %u ms long tone",
                 (unsigned)SHORT_MS, (unsigned)LONG_MS);
        return ESP_OK;
    }

    free(short_tone);
    free(long_tone);
    short_tone = NULL;
    long_tone = NULL;
    if (patterns) {
        vQueueDelete(patterns);
        patterns = NULL;
    }
    gpio_set_level(AMP_ENABLE, 0);
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    return result;
}

void speaker_notify_pattern(uint8_t beeps, bool long_tone)
{
    if (!patterns) {
        return;
    }
    const pattern_t pattern = {
        .beeps = beeps ? beeps : 1,
        .long_tone = long_tone,
    };
    xQueueSend(patterns, &pattern, 0);
}
