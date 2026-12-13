#include "direct_panel.h"

#include "board_view.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "speaker.h"

typedef struct { unsigned model, stop; } group_t;

static const struct { const char *name; unsigned limit; } profiles[] = {
    {"V860 II / 1/128", 7}, {"AD200 Pro / 1/256", 8}, {"AD200 Pro II / 1/512", 9},
};

static void panel_task(void *context)
{
    const direct_panel_actions_t *actions = context;
    direct_screen_t screen = {.model = profiles[0].name, .stop = 7};
    group_t groups[5] = {{0, 7}, {0, 7}, {0, 7}, {0, 7}, {0, 7}};
    board_touch_t start = {0}, last = {0};
    int64_t armed_until = 0;
    int64_t notice_until = 0;
    bool redraw = true;
    bool canceled = false;
    for (;;) {
        board_touch_t touch;
        const int64_t now = esp_timer_get_time();
        if (screen.armed && now >= armed_until) {
            screen.armed = false;
            redraw = true;
        }
        if (screen.notice && now >= notice_until) {
            screen.notice = NULL;
            redraw = true;
        }
        if (board_io_touch(&touch) == ESP_OK) {
            if (touch.points > 1) canceled = true;
            if (touch.points == 1) {
                if (!last.points && !canceled) start = touch;
                last = touch;
            } else if (!touch.points && (last.points || canceled)) {
                const direct_control_t control = canceled ? DIRECT_NONE :
                    board_direct_gesture(screen.group, start.x, start.y, last.x, last.y);
                last.points = 0;
                canceled = false;
                group_t *group = &groups[screen.group];
                if (control >= DIRECT_GROUP_A && control <= DIRECT_GROUP_E) {
                    screen.group = control - DIRECT_GROUP_A;
                    group = &groups[screen.group];
                } else if (control == DIRECT_MODEL) {
                    group->model = (group->model + 1) % (sizeof(profiles) / sizeof(profiles[0]));
                    if (group->stop > profiles[group->model].limit) group->stop = profiles[group->model].limit;
                } else if (control == DIRECT_MORE && group->stop) {
                    --group->stop;
                } else if (control == DIRECT_LESS && group->stop < profiles[group->model].limit) {
                    ++group->stop;
                } else if (control == DIRECT_APPLY) {
                    screen.notice = actions->power('A' + screen.group, group->stop) ? "同步输出" : "输出故障";
                    notice_until = esp_timer_get_time() + 2000000;
                } else if (control == DIRECT_LOCK) {
                    screen.armed = !screen.armed;
                    armed_until = now + 60000000;
                } else if (control == DIRECT_FIRE && screen.armed) {
                    screen.armed = false;
                    const bool sent = actions->fire();
                    if (sent) speaker_notify_shot();
                    screen.notice = sent ? "同步输出" : "输出故障";
                    notice_until = esp_timer_get_time() + 2000000;
                }
                screen.stop = group->stop;
                screen.model = profiles[group->model].name;
                redraw |= control != DIRECT_NONE;
            }
        } else if (last.points) {
            canceled = true;
        }
        if (redraw) {
            redraw = false;
            if (board_io_draw(board_render_direct, &screen) != ESP_OK) {
                ESP_LOGE("direct", "LCD transfer stopped");
                break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(25));
    }
    vTaskDelete(NULL);
}

esp_err_t direct_panel_start(const direct_panel_actions_t *actions)
{
    ESP_RETURN_ON_ERROR(board_io_init(), "direct", "initialize display and touch");
    const esp_err_t audio = speaker_start();
    if (audio != ESP_OK) ESP_LOGW("direct", "Speaker unavailable: %s", esp_err_to_name(audio));
    return xTaskCreate(panel_task, "direct panel", 4096, (void *)actions, 3, NULL) == pdPASS
           ? ESP_OK : ESP_ERR_NO_MEM;
}
