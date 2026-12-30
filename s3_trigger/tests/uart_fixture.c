#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "radio.h"

static const char *TAG = "uart_fixture";
static const uart_port_t PORT = UART_NUM_2;
static unsigned channel = 14, id, fires, test_group;
static uint8_t level_a = 70;
static bool a_enabled = true;

static void reply(const char *text)
{
    uart_write_bytes(PORT, text, strlen(text));
}

static void status(void)
{
    char line[120];
    snprintf(line, sizeof(line), "SET ch=%u id=%02u hotshoe=1 brightness=2 gap=1ms seq=fast burst=3/500ms persistent=1 boot_apply=1\n", channel, id);
    reply(line);
    snprintf(line, sizeof(line), "GROUP A %s %s model=V860 II\n",
             settings_mode_label(a_enabled ? GROUP_MODE_M : GROUP_MODE_OFF), settings_power_label(level_a));
    reply(line);
    reply("GROUP B 手动 1/128 model=AD200 Pro II\n");
    for (char group = 'C'; group <= 'F'; ++group) {
        snprintf(line, sizeof(line), "GROUP %c 关闭 1/128 model=Generic\n", group);
        reply(line);
    }
    reply("MULTI - power=1/128 count=3 hz=5\n");
    snprintf(line, sizeof(line), "TESTGROUP %c (* = all)\n", test_group ? 'A' : '*');
    reply(line);
    snprintf(line, sizeof(line), "RF ready=1 failed=0 fires=%u hotshoe=0 dropped=0 latency=0us \n", fires);
    reply(line);
    reply("BUSY firing=0 burst=0\nHS enabled=1 level=1 (1=open, 0=camera contact closed)\n");
}

static void emulate(const char *line)
{
    unsigned value;
    if (strcmp(line, "STATUS") == 0) {
        status();
    } else if (strcmp(line, "MODE A OFF") == 0) {
        a_enabled = false;
        reply("group A mode 关闭 queued\n");
    } else if (sscanf(line, "POWER A 1/%u", &value) == 1) {
        if (value > 128) {
            reply("group A minimum output is 1/128 for V860 II\n");
            return;
        }
        if (!settings_parse_power(line + strlen("POWER A "), &level_a)) {
            reply("unsupported power; use 1/1..1/512\n");
            return;
        }
        a_enabled = true;
        reply("group A 手动 queued\n");
    } else if (sscanf(line, "CH %u", &value) == 1) {
        channel = value;
        reply("channel updated\n");
    } else if (sscanf(line, "ID %u", &value) == 1) {
        id = value;
        reply("radio id queued; groups re-sent\n");
    } else if (strcmp(line, "TESTGROUP A") == 0) {
        test_group = 1;
        reply("test group A set\n");
    } else if (strcmp(line, "FIRE A") == 0 && test_group == 1 && a_enabled) {
        ++fires;
        reply("queued FIRE\n");
    } else {
        reply("unknown command; try HELP\n");
    }
}

static void fixture_task(void *unused)
{
    char line[48];
    size_t length = 0;
    for (;;) {
        char c;
        if (uart_read_bytes(PORT, &c, 1, pdMS_TO_TICKS(50)) != 1) continue;
        if (c == '\n') {
            line[length] = '\0';
            emulate(line);
            length = 0;
        } else if (length < sizeof(line) - 1) {
            line[length++] = c;
        }
    }
}

static radio_feedback_t wait_radio(ui_model_t *model, bool wait_connection)
{
    const int64_t deadline = esp_timer_get_time() + 1800000;
    while (esp_timer_get_time() < deadline) {
        radio_poll(model);
        const radio_feedback_t feedback = radio_feedback();
        if (feedback != RADIO_NO_EVENT || (wait_connection && model->remote_known)) return feedback;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return RADIO_TIMEOUT;
}

static bool exchange(ui_model_t *model, const char *command, radio_feedback_t expected)
{
    const bool ok = radio_send(command) && wait_radio(model, false) == expected;
    ESP_LOGI(TAG, "%s %s", ok ? "PASS" : "FAIL", command);
    return ok;
}

void uart_fixture_verify(void)
{
    const uart_config_t config = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(PORT, 2048, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PORT, &config));
    ESP_ERROR_CHECK(uart_set_pin(PORT, 39, 38, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE,
                                UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(xTaskCreate(fixture_task, "c3_fixture", 4096, NULL, 4, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);
    vTaskDelay(pdMS_TO_TICKS(3000));

    ui_model_t model = {0};
    const bool online = wait_radio(&model, true) == RADIO_NO_EVENT &&
                        model.remote_known && model.settings.channel == 14 && model.rf.ready;
    ESP_LOGI(TAG, "%s status/6 groups", online ? "PASS" : "FAIL");
    bool ok = online;
    ok &= exchange(&model, "MODE A OFF", RADIO_ACCEPTED) && model.settings.groups[0].mode == GROUP_MODE_OFF;
    ok &= exchange(&model, "POWER A 1/32", RADIO_ACCEPTED) && model.settings.groups[0].level == 50;
    ok &= exchange(&model, "POWER A 1/512", RADIO_REJECTED) && model.settings.groups[0].level == 50;
    ok &= exchange(&model, "CH 8", RADIO_ACCEPTED) && model.settings.channel == 8;
    ok &= exchange(&model, "ID 42", RADIO_ACCEPTED) && model.settings.radio_id == 42;
    ok &= exchange(&model, "TESTGROUP A", RADIO_ACCEPTED) && model.settings.test_group == 1;
    ok &= exchange(&model, "FIRE A", RADIO_QUEUED_FIRE) && model.rf.fires == 1;
    ESP_LOGI(TAG, "UART FIXTURE %s (physical RF disabled)", ok ? "PASS" : "FAIL");
}
