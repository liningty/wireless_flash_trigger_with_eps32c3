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
#include "speaker.h"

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
    char id[4];
    snprintf(id, sizeof(id), "%02u", (unsigned)snapshot.values.radio_id);
    printf("SET ch=%u id=%s hotshoe=%u brightness=%u gap=%ums seq=%s burst=%u/%ums persistent=%u boot_apply=%u\n",
           (unsigned)snapshot.values.channel,
           snapshot.values.radio_id ? id : "OFF",
           (unsigned)snapshot.values.hotshoe, (unsigned)snapshot.values.brightness,
           (unsigned)snapshot.values.sync_gap_ms,
           snapshot.values.full_sequence ? "full" : "fast",
           (unsigned)snapshot.values.burst_count,
           (unsigned)snapshot.values.burst_interval_ms, (unsigned)snapshot.persistent,
           (unsigned)snapshot.values.boot_apply_power);
    for (unsigned index = 0; index < GROUP_COUNT; ++index) {
        const group_setting_t *g = &snapshot.values.groups[index];
        printf("GROUP %c %s %s\n", (char)('A' + index), settings_mode_label(g->mode),
               settings_power_label(g->mode == GROUP_MODE_MULTI ? snapshot.values.multi.level : g->level));
    }
    const multi_setting_t multi = snapshot.values.multi;
    printf("MULTI B power=%s count=%u hz=%u\n", settings_power_label(multi.level),
           (unsigned)multi.count, (unsigned)multi.hz);
    printf("TESTGROUP %c (* = all)\n", snapshot.values.test_group ?
           'A' + snapshot.values.test_group - 1 : '*');
    printf("RF ready=%d failed=%d fires=%lu hotshoe=%lu dropped=%lu latency=%luus %s\n",
           rf.ready, rf.failed, (unsigned long)rf.fires, (unsigned long)rf.hotshoe_fires,
           (unsigned long)rf.dropped, (unsigned long)rf.last_latency_us, rf.error);
    printf("HS enabled=%d level=%d (1=open, 0=camera contact closed)\n",
           hotshoe_get_enabled(), hotshoe_level());
}

static bool save_current(const settings_t *next, const settings_snapshot_t *original)
{
    const esp_err_t err = settings_save(next, original->revision);
    if (err != ESP_OK) {
        printf("save failed: %s\n", esp_err_to_name(err));
    } else if (!original->persistent) {
        puts("settings in RAM only");
    }
    return err == ESP_OK;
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

static int parse_scope(const char *text)
{
    if (strcmp(text, "ALL") == 0) return 0;
    if (text[0] >= 'A' && text[0] <= 'F' && !text[1]) return text[0] - 'A' + 1;
    return -1;
}

static bool parse_multi(const char *text, multi_setting_t *multi)
{
    char power[16], count_text[8], hz_text[8], extra;
    uint8_t level;
    long count, hz;
    if (sscanf(text, "%15s %7s %7s %c", power, count_text, hz_text, &extra) != 3 ||
        !settings_parse_power(power, &level) || !parse_long(count_text, &count) ||
        !parse_long(hz_text, &hz) || hz < 1 || hz > MULTI_HZ_MAX || count < 1 ||
        count > settings_multi_max_count(level, (uint8_t)hz)) return false;
    *multi = (multi_setting_t){.level = level, .count = (uint8_t)count, .hz = (uint8_t)hz};
    return true;
}

static void handle(char *line)
{
    if (strcmp(line, "FIRE") == 0 || strcmp(line, "T") == 0) {
        puts(rf_link_test(RF_SRC_CONSOLE, 0) ? "queued FIRE" : "FIRE not queued");
        return;
    }
    if (strncmp(line, "FIRE ", 5) == 0) {
        const int scope = parse_scope(line + 5);
        if (scope < 0) puts("use FIRE ALL or FIRE A-F");
        else puts(rf_link_test(RF_SRC_CONSOLE, (uint8_t)scope) ? "queued FIRE" : "FIRE not queued");
        return;
    }
    if (strcmp(line, "SYNC") == 0) {
        hotshoe_simulate();
        puts("simulated camera sync");
        return;
    }
    if (strncmp(line, "BEEP", 4) == 0) {
        if (strcmp(line + 4, " LONG") == 0) {
            speaker_notify_pattern(1, true);
            puts("long beep queued");
        } else {
            long count = 1;
            if (line[4] && (!parse_long(line + 4, &count) || count < 1 || count > 6)) {
                puts("use BEEP 1-6 or BEEP LONG");
                return;
            }
            speaker_notify_pattern((uint8_t)count, false);
            printf("beep %ld queued\n", count);
        }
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
        puts("FIRE [ALL|A-F] | TESTGROUP ALL|A-F | SYNC | STATUS | HS ON|OFF | CH n | ID 0-99 | "
             "GAP n | SEQ FAST|FULL | POWER A-F 1/128 | MODE A-F M|TTL|OFF | MODE B MULTI | "
             "MULTI B 1/128 3 5 | BEEP 1-6|LONG | BURST n ms | STOP");
        return;
    }
    const settings_snapshot_t snapshot = settings_get();
    settings_t next = snapshot.values;
    if (strncmp(line, "TESTGROUP ", 10) == 0) {
        const int scope = parse_scope(line + 10);
        if (scope < 0) {
            puts("use TESTGROUP ALL or TESTGROUP A-F");
        } else {
            next.test_group = (uint8_t)scope;
            if (save_current(&next, &snapshot)) printf("test group %s set\n", line + 10);
        }
        return;
    }
    if (strncmp(line, "MULTI ", 6) == 0) {
        if (strncmp(line + 6, "B ", 2) || !parse_multi(line + 8, &next.multi)) {
            puts("use MULTI B 1/128 3 5; power/count/Hz must fit AD200 Pro II limits");
            return;
        }
        next.groups[AD200_PRO_II_GROUP - 1].mode = GROUP_MODE_MULTI;
        if (save_current(&next, &snapshot)) {
            rf_link_apply_group(AD200_PRO_II_GROUP);
            printf("group B Multi %s count=%u hz=%u queued\n", settings_power_label(next.multi.level),
                   (unsigned)next.multi.count, (unsigned)next.multi.hz);
        }
        return;
    }
    if (strncmp(line, "HS ", 3) == 0) {
        next.hotshoe = strcmp(line + 3, "ON") == 0 ? 1 : strcmp(line + 3, "OFF") == 0 ? 0 : 2;
        if (next.hotshoe > 1) {
            puts("use HS ON or HS OFF");
            return;
        }
        if (!save_current(&next, &snapshot)) return;
        hotshoe_set_enabled(next.hotshoe != 0);
        printf("hotshoe %s\n", next.hotshoe ? "on" : "off");
        return;
    }
    if (strncmp(line, "ID ", 3) == 0) {
        long id;
        if (!parse_long(line + 3, &id) || id < 0 || id > 99) {
            puts("use ID 0..99 (0=OFF)");
            return;
        }
        next.radio_id = (uint8_t)id;
        if (!save_current(&next, &snapshot)) return;
        rf_link_set_id(next.radio_id);
        rf_link_apply_all();
        printf("radio id %ld queued; groups re-sent\n", id);
        return;
    }
    if (strncmp(line, "CH ", 3) == 0) {
        long channel;
        if (!parse_long(line + 3, &channel) || channel < 1 || channel > 32) {
            puts("use CH 1..32");
            return;
        }
        next.channel = (uint8_t)channel;
        if (!save_current(&next, &snapshot)) return;
        rf_link_set_channel(next.channel);
        printf("channel %ld\n", channel);
        return;
    }
    if (strncmp(line, "SEQ ", 4) == 0) {
        if (strcmp(line + 4, "FAST") == 0) {
            next.full_sequence = 0;
        } else if (strcmp(line + 4, "FULL") == 0) {
            next.full_sequence = 1;
        } else {
            puts("use SEQ FAST or SEQ FULL");
            return;
        }
        if (!save_current(&next, &snapshot)) return;
        printf("sequence %s\n", next.full_sequence ? "full" : "fast");
        return;
    }
    if (strncmp(line, "GAP ", 4) == 0) {
        long gap;
        if (!parse_long(line + 4, &gap) || (gap != 1 && gap != 5 && gap != 20)) {
            puts("use GAP 1, 5 or 20");
            return;
        }
        next.sync_gap_ms = (uint8_t)gap;
        if (!save_current(&next, &snapshot)) return;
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
        const uint8_t group = (uint8_t)(line[6] - 'A' + 1);
        if (attenuation > settings_power_limit(group)) {
            printf("group %c tops out at %s in this build\n", line[6],
                   settings_power_label(settings_power_limit(group)));
            return;
        }
        if (next.groups[group - 1].mode == GROUP_MODE_MULTI) {
            if (next.multi.count > settings_multi_max_count(attenuation, next.multi.hz)) {
                puts("use MULTI B with a supported power/count/Hz combination");
                return;
            }
            next.multi.level = attenuation;
        } else {
            next.groups[group - 1].level = attenuation;
            if (next.groups[group - 1].mode == GROUP_MODE_OFF) next.groups[group - 1].mode = GROUP_MODE_M;
        }
        if (!save_current(&next, &snapshot)) return;
        rf_link_apply_group(group);
        printf("group %c %s %s queued\n", line[6],
               settings_mode_label(next.groups[group - 1].mode),
               settings_power_label(attenuation));
        return;
    }
    if (strncmp(line, "MODE ", 5) == 0) {
        if (strlen(line) < 8 || line[5] < 'A' || line[5] > 'F' || line[6] != ' ') {
            puts("use MODE A-F M|TTL|OFF or MODE B MULTI");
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
        } else if (strcmp(line + 7, "MULTI") == 0 && group == AD200_PRO_II_GROUP) {
            mode = GROUP_MODE_MULTI;
        } else {
            puts("use MODE A-F M|TTL|OFF or MODE B MULTI");
            return;
        }
        if (mode == GROUP_MODE_TTL && group > 3) {
            puts("Godox TTL is limited to A-C; D-F are manual only");
            return;
        }
        next.groups[group - 1].mode = mode;
        if (!save_current(&next, &snapshot)) return;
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
        if (next.groups[AD200_PRO_II_GROUP - 1].mode == GROUP_MODE_MULTI) {
            puts("use FIRE for one Multi sequence");
            return;
        }
        next.burst_count = (uint8_t)count;
        next.burst_interval_ms = (uint16_t)interval;
        if (save_current(&next, &snapshot)) {
            if (rf_link_start_burst()) printf("burst %ld x %ld ms\n", count, interval);
            else puts("burst not queued");
        }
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
