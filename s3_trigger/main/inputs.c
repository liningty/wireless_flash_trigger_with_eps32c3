#include "inputs.h"

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

enum {
    ENC_A = 4, ENC_B = 5, ENC_SW = 6, TEST_SW = 7,
    ADC_INPUT = ADC_CHANNEL_7, ENCODER_EDGES = 4,
    DEBOUNCE_US = 25000, HOLD_US = 650000,
};

typedef struct {
    bool raw;
    bool stable;
    bool long_sent;
    bool armed;
    int64_t changed;
    int64_t down_at;
} button_t;

static pcnt_unit_handle_t counter;
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration;
static button_t encoder_button, test_button;
static int previous_count;

static void init_encoder(void)
{
    const pcnt_unit_config_t count_config = {
        .low_limit = -30000,
        .high_limit = 30000,
        .flags.accum_count = true,
    };
    ESP_ERROR_CHECK(pcnt_new_unit(&count_config, &counter));
    const pcnt_glitch_filter_config_t glitch = {.max_glitch_ns = 1000};
    ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(counter, &glitch));
    const pcnt_chan_config_t a = {.edge_gpio_num = ENC_A, .level_gpio_num = ENC_B};
    const pcnt_chan_config_t b = {.edge_gpio_num = ENC_B, .level_gpio_num = ENC_A};
    pcnt_channel_handle_t channel_a, channel_b;
    ESP_ERROR_CHECK(pcnt_new_channel(counter, &a, &channel_a));
    ESP_ERROR_CHECK(pcnt_new_channel(counter, &b, &channel_b));
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(channel_a, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                                PCNT_CHANNEL_EDGE_ACTION_DECREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(channel_b, PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                                PCNT_CHANNEL_EDGE_ACTION_INCREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(channel_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                 PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(channel_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                 PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
    ESP_ERROR_CHECK(pcnt_unit_add_watch_point(counter, -30000));
    ESP_ERROR_CHECK(pcnt_unit_add_watch_point(counter, 30000));
    ESP_ERROR_CHECK(pcnt_unit_enable(counter));
    ESP_ERROR_CHECK(pcnt_unit_clear_count(counter));
    ESP_ERROR_CHECK(pcnt_unit_start(counter));
}

void inputs_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = (1ULL << ENC_A) | (1ULL << ENC_B) | (1ULL << ENC_SW) | (1ULL << TEST_SW),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
    init_encoder();
    const adc_oneshot_unit_init_cfg_t adc_config = {.unit_id = ADC_UNIT_1};
    if (adc_oneshot_new_unit(&adc_config, &adc) != ESP_OK) return;
    const adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    if (adc_oneshot_config_channel(adc, ADC_INPUT, &channel) != ESP_OK) return;
    const adc_cali_curve_fitting_config_t cal = {
        .unit_id = ADC_UNIT_1, .chan = ADC_INPUT, .atten = channel.atten, .bitwidth = channel.bitwidth,
    };
    if (adc_cali_create_scheme_curve_fitting(&cal, &calibration) != ESP_OK)
        ESP_LOGW("s3_inputs", "System-voltage calibration unavailable");
}

static bool button_edge(button_t *button, int gpio, int64_t now, bool *hold)
{
    const bool down = gpio_get_level(gpio) == 0;
    if (button->raw != down) {
        button->raw = down;
        button->changed = now;
    }
    if (!down && !button->stable && now - button->changed >= DEBOUNCE_US) button->armed = true;
    if (button->raw != button->stable && now - button->changed >= DEBOUNCE_US) {
        button->stable = down;
        if (down) {
            button->down_at = now;
            button->long_sent = false;
            return button->armed && !hold;
        }
        const bool short_press = button->armed && hold && !button->long_sent;
        button->armed = true;
        return short_press;
    }
    if (hold && button->armed && down && button->stable && !button->long_sent &&
        now - button->down_at >= HOLD_US) {
        button->long_sent = true;
        *hold = true;
    }
    return false;
}

input_event_t inputs_poll(int64_t now)
{
    input_event_t events = {0};
    int count;
    if (pcnt_unit_get_count(counter, &count) == ESP_OK) {
        events.turn = (count - previous_count) / ENCODER_EDGES;
        previous_count += events.turn * ENCODER_EDGES;
    }
    events.press = button_edge(&encoder_button, ENC_SW, now, &events.hold);
    events.test = button_edge(&test_button, TEST_SW, now, NULL);
    return events;
}

int inputs_supply_mv(void)
{
    if (!calibration) return 0;
    int total = 0;
    for (int i = 0; i < 8; ++i) {
        int raw, voltage;
        if (adc_oneshot_read(adc, ADC_INPUT, &raw) != ESP_OK ||
            adc_cali_raw_to_voltage(calibration, raw, &voltage) != ESP_OK) return 0;
        total += voltage;
    }
    const int mv = (total * 28 + 40) / 80;
    // An unwired divider on the development board may float. Suppress that reading.
    return mv >= 2500 && mv <= 4550 ? (mv + 20) / 40 * 40 : 0;
}
