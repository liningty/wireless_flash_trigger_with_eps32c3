#include "console.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hotshoe.h"
#include "rf_link.h"
#include "sdkconfig.h"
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
#ifdef CONFIG_RF_HOTSHOE_MODULE
    const unsigned hotshoe = 0;
#else
    const unsigned hotshoe = snapshot.values.hotshoe;
#endif
    char id[4];
    snprintf(id, sizeof(id), "%02u", (unsigned)snapshot.values.radio_id);
    printf("SET ch=%u id=%s hotshoe=%u brightness=%u gap=%ums seq=%s burst=%u/%ums persistent=%u boot_apply=%u\n",
           (unsigned)snapshot.values.channel,
           snapshot.values.radio_id ? id : "OFF",
           hotshoe, (unsigned)snapshot.values.brightness,
           (unsigned)snapshot.values.sync_gap_ms,
           snapshot.values.full_sequence ? "full" : "fast",
           (unsigned)snapshot.values.burst_count,
           (unsigned)snapshot.values.burst_interval_ms, (unsigned)snapshot.persistent,
           (unsigned)snapshot.values.boot_apply_power);
    for (unsigned index = 0; index < GROUP_COUNT; ++index) {
        const group_setting_t *g = &snapshot.values.groups[index];
        printf("GROUP %c %s %s model=%s\n", (char)('A' + index), settings_mode_label(g->mode),
               settings_power_label(g->mode == GROUP_MODE_MULTI ? snapshot.values.multi.level : g->level),
               settings_receiver_name(snapshot.values.receivers[index]));
    }
    const multi_setting_t multi = snapshot.values.multi;
    const uint8_t multi_group = settings_multi_group(&snapshot.values);
    printf("MULTI %c power=%s count=%u hz=%u\n", multi_group ? 'A' + multi_group - 1 : '-',
           settings_power_label(multi.level),
           (unsigned)multi.count, (unsigned)multi.hz);
    printf("TESTGROUP %c (* = all)\n", snapshot.values.test_group ?
           'A' + snapshot.values.test_group - 1 : '*');
    printf("RF ready=%d failed=%d fires=%lu hotshoe=%lu dropped=%lu latency=%luus %s\n",
           rf.ready, rf.failed, (unsigned long)rf.fires, (unsigned long)rf.hotshoe_fires,
           (unsigned long)rf.dropped, (unsigned long)rf.last_latency_us, rf.error);
    printf("BUSY firing=%d burst=%d\n", rf.firing, rf.burst_running);
    printf("TEST done=%lu group=%u ok=%d\n", (unsigned long)rf.console_tests,
           (unsigned)rf.console_test_group, rf.console_test_ok);
#ifdef CONFIG_RF_HOTSHOE_MODULE
    puts("HS enabled=0 level=1");
#else
    printf("HS enabled=%d level=%d (1=open, 0=camera contact closed)\n",
           hotshoe_get_enabled(), hotshoe_level());
#endif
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

static void modifier_command(const char *line)
{
    char group, extra;
    unsigned value;
    const bool zoom = line[0] == 'Z';
    const bool brightness = line[0] == 'L' && line[1] == 'E';
    if (sscanf(line + (brightness ? 6 : 5), "%c %u %c", &group, &value, &extra) != 2 ||
        group < 'A' || group > 'F') {
        puts("use ZOOM A-F mm, LAMP A-F 0|1 or LEVEL A-F 1..10");
        return;
    }
    if (zoom) {
        bool supported = false;
        for (unsigned i = 0; i < ZOOM_STEP_COUNT; ++i) {
            if (value == settings_zoom_steps[i]) supported = true;
        }
        if (!supported) {
            puts("unsupported zoom");
            return;
        }
    } else if (brightness ? value < 1 || value > 10 : value > 1) {
        puts("unsupported lamp level");
        return;
    }
    const uint8_t key = zoom ? 0xb2 : brightness ? 0xd1 : 0xd3;
    const uint8_t data = brightness ? value * 10 : value;
    puts(rf_link_set_modifier(group - 'A' + 1, key, data) ? "modifier queued" : "modifier not queued");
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

static int parse_receiver(const char *text)
{
    static const char *const names[RECEIVER_COUNT] = {
        [RECEIVER_GENERIC] = "GENERIC",
        [RECEIVER_V860_II] = "V860II",
        [RECEIVER_AD200_PRO] = "AD200PRO",
        [RECEIVER_AD200_PRO_II] = "AD200PROII",
    };
    for (int receiver = 0; receiver < RECEIVER_COUNT; ++receiver) {
        if (strcmp(text, names[receiver]) == 0) return receiver;
    }
    return -1;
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
#ifdef CONFIG_RF_HOTSHOE_MODULE
        puts("unsupported: no hotshoe input in RF module mode");
#else
        hotshoe_simulate();
        puts("simulated camera sync");
#endif
        return;
    }
    if (strncmp(line, "BEEP", 4) == 0) {
#ifdef CONFIG_RF_HOTSHOE_MODULE
        puts("unsupported: no speaker in RF module mode");
#else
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
#endif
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
             "GAP n | SEQ FAST|FULL | POWER A-F 1/128 | MODE A-F M|TTL|OFF|MULTI | "
             "MODEL A-F GENERIC|V860II|AD200PRO|AD200PROII | MULTI A-F 1/128 3 5 | "
             "BEEP 1-6|LONG | BURST n ms | STOP | PRESET SAVE|LOAD 1-6 | RATIO +/- | "
             "ZOOM A-F mm | LAMP A-F 0|1 | LEVEL A-F 1..10");
        return;
    }
    if (strncmp(line, "ZOOM ", 5) == 0 || strncmp(line, "LAMP ", 5) == 0 || strncmp(line, "LEVEL ", 6) == 0) {
        modifier_command(line);
        return;
    }
    const settings_snapshot_t snapshot = settings_get();
    settings_t next = snapshot.values;
    if (strncmp(line, "PRESET ", 7) == 0 || strncmp(line, "RATIO ", 6) == 0) {
        const bool preset = line[0] == 'P';
        char operation[5], extra;
        unsigned slot = 0;
        uint8_t mask = 0;
        if (preset) {
            if (sscanf(line + 7, "%4s %u %c", operation, &slot, &extra) != 2 ||
                slot < 1 || slot > LIGHTING_PRESET_COUNT) {
                puts("use PRESET SAVE|LOAD 1-6");
                return;
            }
            if (strcmp(operation, "SAVE") == 0) {
                if (settings_store_lighting(slot - 1) == ESP_OK) puts("preset saved");
                else puts("save failed: preset storage");
                return;
            }
            if (strcmp(operation, "LOAD") != 0) {
                puts("use PRESET SAVE|LOAD 1-6");
                return;
            }
            if (settings_read_lighting(slot - 1, &next) != ESP_OK) {
                puts("preset empty");
                return;
            }
            mask = (1u << GROUP_COUNT) - 1;
        } else {
            const int attenuation_step = strcmp(line + 6, "+") == 0 ? -10 :
                                         strcmp(line + 6, "-") == 0 ? 10 : 0;
            if (!attenuation_step) {
                puts("use RATIO +/-");
                return;
            }
            if (!settings_shift_manual(&next, attenuation_step)) {
                puts("ratio limit");
                return;
            }
            for (unsigned i = 0; i < GROUP_COUNT; ++i) {
                if (next.groups[i].mode == GROUP_MODE_M) mask |= 1u << i;
            }
        }
        const rf_status_t rf = rf_link_status();
        if (!rf.ready || rf.firing || rf.burst_running) {
            puts("lighting not queued");
            return;
        }
        if (!save_current(&next, &snapshot)) return;
        if (!rf_link_apply_groups(mask)) {
            puts("lighting saved, RF not queued");
        } else {
            puts(preset ? "preset loaded" : "ratio updated");
        }
        return;
    }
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
    if (strncmp(line, "MODEL ", 6) == 0) {
        const int group = line[6] - 'A' + 1;
        const int receiver = group >= 1 && group <= GROUP_COUNT && line[7] == ' '
                             ? parse_receiver(line + 8) : -1;
        if (receiver < 0) {
            puts("use MODEL A-F GENERIC|V860II|AD200PRO|AD200PROII");
            return;
        }
        settings_set_receiver(&next, (uint8_t)group, receiver);
        if (save_current(&next, &snapshot)) {
            rf_link_apply_group((uint8_t)group);
            printf("group %c model=%s minimum=%s mode=%s queued\n", line[6],
                   settings_receiver_name(receiver),
                   settings_power_label(settings_power_limit(&next, (uint8_t)group)),
                   settings_mode_label(next.groups[group - 1].mode));
        }
        return;
    }
    if (strncmp(line, "MULTI ", 6) == 0) {
        const int group = line[6] - 'A' + 1;
        if (group < 1 || group > GROUP_COUNT || line[7] != ' ' || !parse_multi(line + 8, &next.multi)) {
            puts("use MULTI A-F 1/128 3 5");
            return;
        }
        if (!settings_can_multi(&next, (uint8_t)group)) {
            puts("Multi requires an AD200PROII group and only one active Multi group");
            return;
        }
        next.groups[group - 1].mode = GROUP_MODE_MULTI;
        if (save_current(&next, &snapshot)) {
            rf_link_apply_group((uint8_t)group);
            printf("group %c Multi %s count=%u hz=%u queued\n", line[6], settings_power_label(next.multi.level),
                   (unsigned)next.multi.count, (unsigned)next.multi.hz);
        }
        return;
    }
    if (strncmp(line, "HS ", 3) == 0) {
#ifdef CONFIG_RF_HOTSHOE_MODULE
        puts("unsupported: no hotshoe input in RF module mode");
#else
        next.hotshoe = strcmp(line + 3, "ON") == 0 ? 1 : strcmp(line + 3, "OFF") == 0 ? 0 : 2;
        if (next.hotshoe > 1) {
            puts("use HS ON or HS OFF");
            return;
        }
        if (!save_current(&next, &snapshot)) return;
        hotshoe_set_enabled(next.hotshoe != 0);
        printf("hotshoe %s\n", next.hotshoe ? "on" : "off");
#endif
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
        const uint8_t limit = settings_power_limit(&next, group);
        if (attenuation > limit) {
            printf("group %c minimum output is %s for %s\n", line[6],
                   settings_power_label(limit), settings_receiver_name(next.receivers[group - 1]));
            return;
        }
        if (next.groups[group - 1].mode == GROUP_MODE_MULTI) {
            if (next.multi.count > settings_multi_max_count(attenuation, next.multi.hz)) {
                puts("use MULTI A-F with a supported power/count/Hz combination");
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
            puts("use MODE A-F M|TTL|OFF|MULTI");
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
        } else if (strcmp(line + 7, "MULTI") == 0) {
            if (!settings_can_multi(&next, group)) {
                puts("Multi requires an AD200PROII group and only one active Multi group");
                return;
            }
            mode = GROUP_MODE_MULTI;
        } else {
            puts("use MODE A-F M|TTL|OFF|MULTI");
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
        if (settings_multi_group(&next)) {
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
