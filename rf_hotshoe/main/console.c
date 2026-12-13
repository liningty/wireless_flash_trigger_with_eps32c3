#include "console.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hotshoe.h"
#include "rf_link.h"
#include "settings.h"

#define TAG "console"

static bool command_line(char *line, size_t capacity)
{
    size_t length = 0;
    bool overflow = false;
    for (;;) {
        const int character = getchar();
        if (character == EOF) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(10));
        } else if (character == '\r' || character == '\n') {
            if (length || overflow) {
                line[length] = 0;
                return !overflow;
            }
        } else if (character != '\0' && length + 1 < capacity) {
            line[length++] = (char)character;
        } else {
            overflow = true;
        }
    }
}

static void status(void)
{
    const settings_snapshot_t snapshot = settings_get();
    const rf_status_t rf = rf_link_status();
    printf("SET ch=%u hotshoe=%u brightness=%u gap=%ums seq=%s burst=%u/%ums\n",
           (unsigned)snapshot.values.channel,
           (unsigned)snapshot.values.hotshoe, (unsigned)snapshot.values.brightness,
           (unsigned)snapshot.values.sync_gap_ms,
           snapshot.values.full_sequence ? "full" : "fast",
           (unsigned)snapshot.values.burst_count,
           (unsigned)snapshot.values.burst_interval_ms);
    for (unsigned index = 0; index < GROUP_COUNT; ++index) {
        const group_setting_t *g = &snapshot.values.groups[index];
        printf("GROUP %c %s %s\n", (char)('A' + index), settings_mode_label(g->mode),
               settings_power_label(g->level));
    }
    printf("RF ready=%d failed=%d fires=%lu hotshoe=%lu dropped=%lu latency=%luus %s\n",
           rf.ready, rf.failed, (unsigned long)rf.fires, (unsigned long)rf.hotshoe_fires,
           (unsigned long)rf.dropped, (unsigned long)rf.last_latency_us, rf.error);
    printf("HS enabled=%d level=%d (1=open, 0=camera contact closed)\n",
           hotshoe_get_enabled(), hotshoe_level());
}

static void save_current(const settings_t *next)
{
    const esp_err_t err = settings_save(next, settings_get().revision);
    if (err != ESP_OK) {
        printf("save failed: %s\n", esp_err_to_name(err));
    }
}

static bool parse_long(const char *text, long *value)
{
    char *end = NULL;
    const long parsed = strtol(text, &end, 10);
    if (!text[0] || !end || *end) {
        return false;
    }
    *value = parsed;
    return true;
}

static void handle(char *line)
{
    if (strcmp(line, "FIRE") == 0 || strcmp(line, "T") == 0) {
        puts(rf_link_fire(RF_SRC_CONSOLE) ? "queued FIRE" : "FIRE not queued");
        return;
    }
    if (strcmp(line, "SYNC") == 0) {
        hotshoe_simulate();
        puts("simulated camera sync");
        return;
    }
    if (strcmp(line, "STOP") == 0) {
        rf_link_stop_burst();
        puts("burst stop requested");
        return;
    }
    if (strcmp(line, "STATUS") == 0) {
        status();
        return;
    }
    if (strcmp(line, "HELP") == 0 || strcmp(line, "?") == 0) {
        puts("FIRE | SYNC | STATUS | HS ON|OFF | CH n | GAP n | SEQ FAST|FULL | "
             "POWER A-F 1/128 | MODE A-F M|TTL|OFF | BURST n ms | STOP");
        return;
    }
    if (strncmp(line, "HS ", 3) == 0) {
        settings_t next = settings_get().values;
        next.hotshoe = strcmp(line + 3, "ON") == 0 ? 1 : strcmp(line + 3, "OFF") == 0 ? 0 : 2;
        if (next.hotshoe > 1) {
            puts("use HS ON or HS OFF");
            return;
        }
        save_current(&next);
        hotshoe_set_enabled(next.hotshoe != 0);
        printf("hotshoe %s\n", next.hotshoe ? "on" : "off");
        return;
    }
    if (strncmp(line, "CH ", 3) == 0) {
        long channel;
        if (!parse_long(line + 3, &channel) || channel < 1 || channel > 32) {
            puts("use CH 1..32");
            return;
        }
        settings_t next = settings_get().values;
        next.channel = (uint8_t)channel;
        save_current(&next);
        rf_link_set_channel(next.channel);
        printf("channel %ld\n", channel);
        return;
    }
    if (strncmp(line, "SEQ ", 4) == 0) {
        settings_t next = settings_get().values;
        if (strcmp(line + 4, "FAST") == 0) {
            next.full_sequence = 0;
        } else if (strcmp(line + 4, "FULL") == 0) {
            next.full_sequence = 1;
        } else {
            puts("use SEQ FAST or SEQ FULL");
            return;
        }
        save_current(&next);
        printf("sequence %s\n", next.full_sequence ? "full" : "fast");
        return;
    }
    if (strncmp(line, "GAP ", 4) == 0) {
        long gap;
        if (!parse_long(line + 4, &gap) || (gap != 1 && gap != 5 && gap != 20)) {
            puts("use GAP 1, 5 or 20");
            return;
        }
        settings_t next = settings_get().values;
        next.sync_gap_ms = (uint8_t)gap;
        save_current(&next);
        printf("gap %ld ms\n", gap);
        return;
    }
    if (strncmp(line, "POWER ", 6) == 0) {
        if (strlen(line) < 9 || line[6] < 'A' || line[6] > 'F' || line[7] != ' ') {
            puts("use POWER A-F 1/128");
            return;
        }
        uint8_t attenuation;
        if (!settings_parse_power(line + 8, &attenuation)) {
            puts("unsupported power; use 1/1..1/512");
            return;
        }
        settings_t next = settings_get().values;
        const uint8_t group = (uint8_t)(line[6] - 'A' + 1);
        if (attenuation > settings_power_limit(group)) {
            printf("group %c tops out at %s in this build\n", line[6],
                   settings_power_label(settings_power_limit(group)));
            return;
        }
        next.groups[group - 1].level = attenuation;
        if (next.groups[group - 1].mode == GROUP_MODE_OFF) {
            next.groups[group - 1].mode = GROUP_MODE_M;
        }
        save_current(&next);
        rf_link_apply_group(group);
        printf("group %c %s %s queued\n", line[6],
               settings_mode_label(next.groups[group - 1].mode),
               settings_power_label(attenuation));
        return;
    }
    if (strncmp(line, "MODE ", 5) == 0) {
        if (strlen(line) < 8 || line[5] < 'A' || line[5] > 'F' || line[6] != ' ') {
            puts("use MODE A-F M|TTL|OFF");
            return;
        }
        const uint8_t group = (uint8_t)(line[5] - 'A' + 1);
        uint8_t mode;
        if (strcmp(line + 7, "M") == 0) {
            mode = GROUP_MODE_M;
        } else if (strcmp(line + 7, "TTL") == 0) {
            mode = GROUP_MODE_TTL;
        } else if (strcmp(line + 7, "OFF") == 0) {
            mode = GROUP_MODE_OFF;
        } else {
            puts("use MODE A-F M|TTL|OFF");
            return;
        }
        if (mode == GROUP_MODE_TTL && group > 3) {
            puts("Godox TTL is limited to A-C; D-F are manual only");
            return;
        }
        settings_t next = settings_get().values;
        next.groups[group - 1].mode = mode;
        save_current(&next);
        rf_link_apply_group(group);
        printf("group %c mode %s queued\n", line[5], settings_mode_label(mode));
        return;
    }
    if (strncmp(line, "BURST ", 6) == 0) {
        long count, interval;
        char *space = strchr(line + 6, ' ');
        if (!space) {
            puts("use BURST 3 500");
            return;
        }
        *space = 0;
        if (!parse_long(line + 6, &count) || !parse_long(space + 1, &interval) ||
            count < 1 || count > 9 || interval < 200 || interval > 5000) {
            puts("use BURST 1..9 200..5000");
            return;
        }
        settings_t next = settings_get().values;
        next.burst_count = (uint8_t)count;
        next.burst_interval_ms = (uint16_t)interval;
        save_current(&next);
        rf_link_start_burst();
        printf("burst %ld x %ld ms\n", count, interval);
        return;
    }
    puts("unknown command; try HELP");
}

static void console_task(void *arg)
{
    (void)arg;
    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);
    for (;;) {
        char line[48];
        if (!command_line(line, sizeof(line))) {
            continue;
        }
        handle(line);
    }
}

void console_start(void)
{
    if (xTaskCreate(console_task, "console", 4096, NULL, 2, NULL) != pdPASS) {
        ESP_LOGE(TAG, "cannot start console");
    }
}
