#include "radio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"

enum {
#ifdef S3_UART_FIXTURE
    RF_UART = UART_NUM_1, RF_TX = 38, RF_RX = 39,
#else
    RF_UART = UART_NUM_1, RF_TX = 17, RF_RX = 18,
#endif
    POLL_US = 700000, REPLY_US = 450000, OFFLINE_US = 2200000,
    GROUP_MASK = (1 << GROUP_COUNT) - 1,
};

static const char *TAG = "s3_radio";
static settings_t received;
static rf_status_t receiver_rf;
static bool reading;
static bool status_pending;
static bool status_requested;
static bool command_pending;
static bool accepted;
static bool rejected;
static radio_feedback_t command_result;
static bool fire_command;
static bool have_rf, have_scope, have_multi, have_busy;
static unsigned groups_seen;
static int64_t last_reply;
static int64_t request_deadline;
static int64_t next_poll;
static int64_t estimated_burst_end;
static bool burst_pending;
static radio_feedback_t feedback;
static char line_buffer[240];
static size_t line_length;
static bool line_overflow;

void radio_init(void)
{
    const uart_config_t config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(RF_UART, 2048, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(RF_UART, &config));
    ESP_ERROR_CHECK(uart_set_pin(RF_UART, RF_TX, RF_RX, UART_PIN_NO_CHANGE,
                                UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    gpio_pullup_en(RF_RX);
}

static bool send_line(const char *text)
{
    const size_t length = strlen(text);
    return uart_write_bytes(RF_UART, text, length) == length;
}

void radio_refresh(void)
{
    status_requested = true;
}

static bool start_status(int64_t now)
{
    if (!send_line("STATUS\n")) return false;
    reading = false;
    status_pending = true;
    status_requested = false;
    request_deadline = now + REPLY_US;
    return true;
}

bool radio_send(const char *command)
{
    if (!last_reply || command_pending || esp_timer_get_time() - last_reply >= OFFLINE_US) return false;
    char request[64];
    const int length = snprintf(request, sizeof(request), "%s\n", command);
    if (length <= 0 || length >= sizeof(request) || !send_line(request)) return false;
    ESP_LOGI(TAG, "TX %s", command);
    command_pending = true;
    accepted = false;
    rejected = false;
    command_result = RADIO_NO_EVENT;
    fire_command = strncmp(command, "FIRE ", 5) == 0;
    burst_pending = strncmp(command, "BURST ", 6) == 0;
    if (strcmp(command, "STOP") == 0) estimated_burst_end = 0;
    status_requested = true;
    return true;
}

radio_feedback_t radio_feedback(void)
{
    const radio_feedback_t value = feedback;
    feedback = RADIO_NO_EVENT;
    return value;
}

static bool parse_settings(const char *line, settings_t *out)
{
    unsigned ch, hs, brightness, gap, count, interval, persistent, boot_apply;
    char id[4], seq[6];
    if (sscanf(line, "SET ch=%u id=%3s hotshoe=%u brightness=%u gap=%ums seq=%5s burst=%u/%ums persistent=%u boot_apply=%u",
               &ch, id, &hs, &brightness, &gap, seq, &count, &interval, &persistent, &boot_apply) != 10 ||
        ch < 1 || ch > 32 || hs > 1 || brightness > 2 || (gap != 1 && gap != 5 && gap != 20) ||
        count < 1 || count > 9 || interval < 200 || interval > 5000 ||
        boot_apply > 1 || (strcmp(seq, "fast") && strcmp(seq, "full"))) return false;
    char *end;
    const long value = strcmp(id, "OFF") == 0 ? 0 : strtol(id, &end, 10);
    if (strcmp(id, "OFF") != 0 && (*end || value < 0 || value > 99)) return false;

    out->channel = ch;
    out->radio_id = value;
    out->hotshoe = hs;
    out->brightness = brightness;
    out->sync_gap_ms = gap;
    out->full_sequence = strcmp(seq, "full") == 0;
    out->burst_count = count;
    out->burst_interval_ms = interval;
    out->boot_apply_power = boot_apply;
    return true;
}

static unsigned parse_group(const char *line, settings_t *out)
{
    char group, mode[12], power[16], receiver[20];
    if (sscanf(line, "GROUP %c %11s %15s model=%19[^\r\n]", &group, mode, power, receiver) != 4 ||
        group < 'A' || group > 'F') return 0;
    const unsigned index = group - 'A';
    uint8_t level;
    if (!settings_parse_power(power, &level)) return 0;
    for (unsigned m = GROUP_MODE_OFF; m <= GROUP_MODE_MULTI; ++m) {
        if (strcmp(mode, settings_mode_label(m)) != 0) continue;
        for (unsigned r = 0; r < RECEIVER_COUNT; ++r) {
            if (strcmp(receiver, settings_receiver_name(r)) != 0) continue;
            out->groups[index] = (group_setting_t){m, level};
            out->receivers[index] = r;
            return 1u << index;
        }
    }
    return 0;
}

static void consume_feedback(const char *line)
{
    if (!command_pending) return;
    if (strcmp(line, "preset empty") == 0) command_result = RADIO_PRESET_EMPTY;
    if (strcmp(line, "ratio limit") == 0) command_result = RADIO_RATIO_LIMIT;
    if (strcmp(line, "lighting saved, RF not queued") == 0) command_result = RADIO_LIGHTING_NOT_SENT;
    if (strcmp(line, "preset saved") == 0) command_result = RADIO_PRESET_SAVED;
    if (strcmp(line, "preset loaded") == 0 || strcmp(line, "ratio updated") == 0 ||
        strcmp(line, "modifier queued") == 0) command_result = RADIO_LIGHTING_QUEUED;
    if (strncmp(line, "use ", 4) == 0 || strncmp(line, "unknown command", 15) == 0 ||
        strncmp(line, "save failed", 11) == 0 || strstr(line, "not queued") ||
        strstr(line, "minimum output") || strstr(line, "requires") ||
        strncmp(line, "unsupported", 11) == 0 || strncmp(line, "Godox TTL", 9) == 0) {
        rejected = true;
        ESP_LOGW(TAG, "C3 %s", line);
        return;
    }
    if (strncmp(line, "queued FIRE", 11) == 0 || strncmp(line, "channel ", 8) == 0 ||
        strncmp(line, "radio id ", 9) == 0 || strncmp(line, "sequence ", 9) == 0 ||
        strncmp(line, "hotshoe ", 8) == 0 || strncmp(line, "gap ", 4) == 0 ||
        strncmp(line, "test group ", 11) == 0 || strncmp(line, "burst ", 6) == 0 ||
        (strncmp(line, "group ", 6) == 0 && strstr(line, "queued"))) {
        accepted = true;
        if (fire_command && strncmp(line, "queued FIRE", 11) == 0) {
            ESP_LOGI(TAG, "C3 queued FIRE");
        }
    }
}

static void process_line(char *line, ui_model_t *panel, int64_t now)
{
    if (!status_pending) {
        consume_feedback(line);
        return;
    }
    if (strncmp(line, "SET ", 4) == 0) {
        received = panel->settings;
        receiver_rf = (rf_status_t){0};
        groups_seen = 0;
        have_rf = have_scope = have_multi = have_busy = false;
        reading = parse_settings(line, &received);
        return;
    }
    if (!reading) {
        consume_feedback(line);
        return;
    }
    if (strncmp(line, "GROUP ", 6) == 0) {
        groups_seen |= parse_group(line, &received);
    } else if (strncmp(line, "MULTI ", 6) == 0) {
        char group, power[16];
        unsigned count, hz;
        uint8_t level;
        have_multi = sscanf(line, "MULTI %c power=%15s count=%u hz=%u", &group, power, &count, &hz) == 4 &&
                     settings_parse_power(power, &level) && hz > 0 && hz <= 99 &&
                     count > 0 && count <= settings_multi_max_count(level, hz);
        if (have_multi) received.multi = (multi_setting_t){level, count, hz};
    } else if (strncmp(line, "TESTGROUP ", 10) == 0) {
        char group;
        have_scope = sscanf(line, "TESTGROUP %c", &group) == 1 &&
                     (group == '*' || (group >= 'A' && group <= 'F'));
        if (have_scope) received.test_group = group == '*' ? 0 : group - 'A' + 1;
    } else if (strncmp(line, "RF ", 3) == 0) {
        int ready, failed, offset = 0;
        unsigned long fires, hotshoe, dropped, latency;
        have_rf = sscanf(line, "RF ready=%d failed=%d fires=%lu hotshoe=%lu dropped=%lu latency=%luus %n",
                         &ready, &failed, &fires, &hotshoe, &dropped, &latency, &offset) == 6 && offset > 0;
        if (have_rf) {
            receiver_rf.ready = ready != 0;
            receiver_rf.failed = failed != 0;
            receiver_rf.fires = fires;
            receiver_rf.hotshoe_fires = hotshoe;
            receiver_rf.dropped = dropped;
            receiver_rf.last_latency_us = latency;
            if (hotshoe != panel->rf.hotshoe_fires) receiver_rf.last_hotshoe_latency_us = latency;
            else receiver_rf.last_hotshoe_latency_us = panel->rf.last_hotshoe_latency_us;
            snprintf(receiver_rf.error, sizeof(receiver_rf.error), "%s", line + offset);
        }
    } else if (strncmp(line, "BUSY ", 5) == 0) {
        int firing, burst;
        have_busy = sscanf(line, "BUSY firing=%d burst=%d", &firing, &burst) == 2;
        if (have_busy) {
            receiver_rf.firing = firing != 0;
            receiver_rf.burst_running = burst != 0;
        }
    } else if (strncmp(line, "TEST ", 5) == 0) {
        unsigned long completed;
        unsigned group, ok;
        if (sscanf(line, "TEST done=%lu group=%u ok=%u", &completed, &group, &ok) == 3 &&
            group <= GROUP_COUNT && ok <= 1) {
            receiver_rf.console_tests = completed;
            receiver_rf.console_test_group = group;
            receiver_rf.console_test_ok = ok != 0;
        }
    } else if (strncmp(line, "HS enabled=", 11) == 0) {
        reading = false;
        status_pending = false;
        if (!(have_rf && have_scope && have_multi && groups_seen == GROUP_MASK)) return;
        if (!panel->remote_known) {
            ESP_LOGI(TAG, "C3 status received");
        } else if (receiver_rf.fires > panel->rf.fires) {
            ESP_LOGI(TAG, "C3 completed RF trigger: fires=%lu latency=%luus",
                     (unsigned long)receiver_rf.fires, (unsigned long)receiver_rf.last_latency_us);
        }
        panel->remote_known = true;
        last_reply = now;
        next_poll = now + POLL_US;

        // Ordinary status refreshes can finish just before a newly submitted command.
        // Only a fresh STATUS issued after the echo can settle that command.
        if (command_pending && !status_requested) {
            if (accepted && burst_pending) {
                estimated_burst_end = now + (int64_t)received.burst_count * received.burst_interval_ms * 1000;
            }
            feedback = command_result != RADIO_NO_EVENT ? command_result : rejected ? RADIO_REJECTED : accepted ?
                       (fire_command ? RADIO_QUEUED_FIRE : RADIO_ACCEPTED) : RADIO_TIMEOUT;
            command_pending = false;
        }
        if (!have_busy) receiver_rf.burst_running = now < estimated_burst_end;
        receiver_rf.last_fire_us = receiver_rf.fires != panel->rf.fires ? now : panel->rf.last_fire_us;
        panel->settings = received;
        panel->rf = receiver_rf;
    } else {
        consume_feedback(line);
    }
}

void radio_poll(ui_model_t *panel)
{
    uint8_t bytes[512];
    const int64_t now = esp_timer_get_time();
    const int length = uart_read_bytes(RF_UART, bytes, sizeof(bytes), 0);
    for (int i = 0; i < length; ++i) {
        const uint8_t c = bytes[i];
        if (c == '\r' || c == '\n') {
            if (line_length && !line_overflow) {
                line_buffer[line_length] = 0;
                process_line(line_buffer, panel, now);
            }
            line_length = 0;
            line_overflow = false;
        } else if (c && line_length < sizeof(line_buffer) - 1) {
            line_buffer[line_length++] = c;
        } else {
            line_overflow = true;
        }
    }
    if (status_pending && now >= request_deadline) {
        status_pending = reading = false;
        if (command_pending && !status_requested) {
            feedback = RADIO_TIMEOUT;
            command_pending = false;
        }
        next_poll = now + POLL_US;
    }
    if (panel->remote_known && now - last_reply >= OFFLINE_US) {
        panel->remote_known = false;
        panel->rf = (rf_status_t){0};
        ESP_LOGW(TAG, "C3 status timeout");
    }
    if (!status_pending && (status_requested || now >= next_poll) && !start_status(now)) {
        next_poll = now + POLL_US;
        status_requested = false;
        if (command_pending) {
            feedback = RADIO_TIMEOUT;
            command_pending = false;
        }
    }
}
