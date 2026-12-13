#include "speaker.h"

#include <stdint.h>
#include <stdatomic.h>
#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "es8311.h"
#include "esp_check.h"
#include "esp_efuse.h"
#include "esp_efuse_table.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "speaker"

enum {
    SAMPLE_RATE = 16000,
    CLOCK_MULTIPLE = 384,
    TONE_FRAMES = SAMPLE_RATE * 80 / 1000,
    TONE_BYTES = TONE_FRAMES * 2 * sizeof(int16_t),
    RAMP_FRAMES = SAMPLE_RATE * 6 / 1000,
    AMP_ENABLE = GPIO_NUM_13,
};

static int16_t *tone;
static _Atomic(TaskHandle_t) player;

static void make_tone(void)
{
    // 1 kHz at 16 kHz. The ramps prevent sharp edges at either end of the beep.
    static const int16_t sine[] = {
        0, 2487, 4596, 6005, 6500, 6005, 4596, 2487,
        0, -2487, -4596, -6005, -6500, -6005, -4596, -2487,
    };
    for (int index = 0; index < TONE_FRAMES; ++index) {
        int ramp = TONE_FRAMES - 1 - index;
        if (ramp > index) {
            ramp = index;
        }
        if (ramp > RAMP_FRAMES) {
            ramp = RAMP_FRAMES;
        }
        const int16_t value = sine[index % 16] * ramp / RAMP_FRAMES;
        tone[index * 2] = value;
        tone[index * 2 + 1] = value;
    }
}

static void play_task(void *arg)
{
    i2s_chan_handle_t tx = arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        size_t written = 0;
        const esp_err_t err = i2s_channel_write(tx, tone, TONE_BYTES, &written, 200);
        if (err != ESP_OK || written != TONE_BYTES) {
            ESP_LOGW(TAG, "Tone transfer incomplete: %s (%u bytes)", esp_err_to_name(err), (unsigned)written);
        } else {
            ESP_LOGI(TAG, "Shot tone queued");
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
        ESP_LOGW(TAG, "GPIO11 is reserved for VDD_SPI; leaving audio disabled");
        return ESP_ERR_NOT_SUPPORTED;
    }
    ESP_RETURN_ON_ERROR(gpio_set_level(AMP_ENABLE, 0), TAG, "set amp output");
    ESP_RETURN_ON_ERROR(gpio_set_direction(AMP_ENABLE, GPIO_MODE_OUTPUT), TAG, "configure amp output");

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.auto_clear = true;
    channel.dma_desc_num = 4;
    channel.dma_frame_num = 64;
    i2s_chan_handle_t tx;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &tx, NULL), TAG, "allocate I2S TX");

    const i2s_std_config_t i2s = {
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

    esp_err_t result = i2s_channel_init_std_mode(tx, &i2s);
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
        tone = malloc(TONE_BYTES);
        result = tone ? gpio_set_level(AMP_ENABLE, 1) : ESP_ERR_NO_MEM;
    }
    if (result == ESP_OK) {
        make_tone();
        TaskHandle_t task;
        if (xTaskCreate(play_task, "shot tone", 3072, tx, 4, &task) == pdPASS) {
            atomic_store_explicit(&player, task, memory_order_release);
            ESP_LOGI(TAG, "ES8311 and I2S ready");
            return ESP_OK;
        }
        result = ESP_ERR_NO_MEM;
    }
    free(tone);
    tone = NULL;
    gpio_set_level(AMP_ENABLE, 0);
    i2s_channel_disable(tx);
    i2s_del_channel(tx);
    return result;
}

void speaker_notify_shot(void)
{
    TaskHandle_t task = atomic_load_explicit(&player, memory_order_acquire);
    if (task) {
        xTaskNotifyGive(task);
    }
}
