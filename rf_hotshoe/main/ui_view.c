#include "ui_view.h"

#include <stddef.h>
#include <stdio.h>

#include "ui_font.h"

#define RGB(r, g, b) ((uint16_t)((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | ((b) >> 3)))
#define BG     RGB(13, 21, 28)
#define CARD   RGB(24, 38, 48)
#define RAISED RGB(39, 57, 68)
#define DIVIDE RGB(63, 82, 94)
#define WHITE  RGB(241, 248, 250)
#define MUTED  RGB(173, 194, 204)
#define MINT   RGB(126, 242, 201)
#define AMBER  RGB(255, 198, 130)
#define RED    RGB(255, 153, 158)

typedef struct { int x, y, w, h; } box_t;
typedef struct { int top; uint16_t *pixels; } strip_t;
typedef enum { SMALL, MEDIUM, LARGE } size_tier_t;

static const box_t ch_pill = {116, 10, 64, 26};
static const box_t settings_btn = {186, 10, 42, 26};
static const box_t back_btn = {176, 10, 52, 26};
static const box_t status_card = {12, 46, 216, 78};
static const box_t id_pill = {150, 54, 64, 26};
static const box_t panel_ch_pill = {116, 49, 58, 26};
static const box_t panel_settings_btn = {178, 49, 44, 26};
static const box_t panel_id_pill = {150, 79, 64, 23};
static const box_t scope_btn = {10, 252, 57, 48};
static const box_t test_btn = {74, 252, 84, 48};
static const box_t burst_btn = {168, 252, 62, 48};

static const uint8_t attenuation_list[] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90};

static box_t group_tile(int index)
{
    return (box_t){10 + (index % 3) * 76, 130 + (index / 3) * 60, 68, 54};
}

static box_t mode_box(int index, bool multi_available)
{
    if (multi_available) return (box_t){10 + index * 55, 52, 51, 40};
    return (box_t){10 + index * 76, 52, 68, 40};
}

static box_t level_cell(int index)
{
    return (box_t){12 + (index % 2) * 114, 124 + (index / 2) * 37, 102, 34};
}

static box_t settings_row(int index)
{
    return (box_t){12, 44 + index * 34, 216, 30};
}

static box_t channel_minus(void) { return (box_t){30, 180, 70, 60}; }
static box_t channel_plus(void) { return (box_t){140, 180, 70, 60}; }
static box_t channel_preset(int index) { return (box_t){12 + index * 54, 256, 48, 36}; }

static box_t burst_count_card(void) { return (box_t){12, 60, 216, 56}; }
static box_t burst_interval_card(void) { return (box_t){12, 128, 216, 56}; }
static box_t burst_minus(void) { return (box_t){150, 72, 34, 32}; }
static box_t burst_plus(void) { return (box_t){188, 72, 34, 32}; }
static box_t burst_int_minus(void) { return (box_t){150, 140, 34, 32}; }
static box_t burst_int_plus(void) { return (box_t){188, 140, 34, 32}; }
static box_t burst_start_btn(void) { return (box_t){12, 232, 216, 44}; }
static box_t multi_row(int row) { return (box_t){12, 51 + row * 55, 216, 49}; }
static box_t multi_step(int row, bool up) { return (box_t){up ? 180 : 133, 57 + row * 55, 40, 37}; }
static const box_t multi_save_btn = {12, 250, 216, 49};
static box_t scope_cell(int group)
{
    return (box_t){12 + (group % 2) * 114, 78 + (group / 2) * 55, 102, 48};
}

static box_t id_key(int index)
{
    return (box_t){12 + (index % 3) * 76, 108 + (index / 3) * 38, 68, 34};
}

static const box_t id_confirm_btn = {60, 260, 120, 32};
static const box_t id_display = {60, 46, 120, 54};
static const box_t receiver_btn = {74, 10, 94, 26};

static box_t receiver_row(int index) { return (box_t){12, 54 + index * 54, 216, 46}; }

static bool contains(box_t box, int x, int y)
{
    return x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
}

static void fill(const strip_t *strip, box_t box, uint16_t color)
{
    const int top = box.y > strip->top ? box.y : strip->top;
    const int end = box.y + box.h;
    const int bottom = end < strip->top + UI_STRIP ? end : strip->top + UI_STRIP;
    const uint16_t wire = __builtin_bswap16(color);
    for (int y = top; y < bottom; ++y) {
        uint16_t *dst = strip->pixels + (y - strip->top) * UI_WIDTH + box.x;
        for (int x = 0; x < box.w; ++x) {
            dst[x] = wire;
        }
    }
}

static void rounded(const strip_t *strip, box_t box, uint16_t color)
{
    static const uint8_t corners[] = {9, 6, 4, 3, 2, 1, 1, 1};
    const int edge = sizeof(corners);
    fill(strip, (box_t){box.x, box.y + edge, box.w, box.h - 2 * edge}, color);
    for (int row = 0; row < edge; ++row) {
        const int cut = corners[row];
        fill(strip, (box_t){box.x + cut, box.y + row, box.w - 2 * cut, 1}, color);
        fill(strip, (box_t){box.x + cut, box.y + box.h - row - 1, box.w - 2 * cut, 1}, color);
    }
}

typedef struct { int width, height, stride; const uint8_t *glyphs; } font_t;
static const font_t fonts[] = {
    {14, 17, 4, &font_14[0][0]},
    {18, 22, 5, &font_18[0][0]},
    {22, 27, 6, &font_22[0][0]},
};

static uint16_t utf8_next(const char **text)
{
    const unsigned char *s = (const unsigned char *)*text;
    uint16_t code = *s++;
    if (code >= 0xe0 && code < 0xf0 && s[0] && s[1]) {
        code = (uint16_t)(((code & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63));
        s += 2;
    } else if (code >= 0xc0 && code < 0xe0 && s[0]) {
        code = (uint16_t)(((code & 31) << 6) | (s[0] & 63));
        ++s;
    }
    *text = (const char *)s;
    return code;
}

static const uint8_t *glyph(const font_t *font, uint16_t code)
{
    size_t low = 0, high = sizeof(font_codes) / sizeof(font_codes[0]);
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (font_codes[middle] < code) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low == sizeof(font_codes) / sizeof(font_codes[0]) || font_codes[low] != code) {
        low = FONT_FALLBACK;
    }
    return font->glyphs + low * (1 + font->height * font->stride);
}

static int text_width(const char *text, size_tier_t size)
{
    int width = 0;
    while (*text) {
        width += *glyph(&fonts[size], utf8_next(&text));
    }
    return width;
}

static uint16_t mix(uint16_t background, uint16_t foreground, unsigned opacity)
{
    const unsigned rest = 3 - opacity;
    const unsigned red = ((background >> 11) * rest + (foreground >> 11) * opacity + 1) / 3;
    const unsigned green = (((background >> 5) & 63) * rest + ((foreground >> 5) & 63) * opacity + 1) / 3;
    const unsigned blue = ((background & 31) * rest + (foreground & 31) * opacity + 1) / 3;
    return (uint16_t)(red << 11 | green << 5 | blue);
}

static void text_at(const strip_t *strip, int x, int y, size_tier_t size, const char *text, uint16_t ink)
{
    const font_t *font = &fonts[size];
    if (y >= strip->top + UI_STRIP || y + font->height <= strip->top) {
        return;
    }
    for (; *text && x < UI_WIDTH;) {
        const uint8_t *bitmap = glyph(font, utf8_next(&text));
        const int advance = *bitmap++;
        for (int row = 0; row < font->height; ++row) {
            if (y + row < strip->top || y + row >= strip->top + UI_STRIP) {
                continue;
            }
            uint16_t *dst = strip->pixels + (y + row - strip->top) * UI_WIDTH;
            const uint8_t *source = bitmap + row * font->stride;
            for (int col = 0; col < font->width && x + col < UI_WIDTH; ++col) {
                if (x + col < 0) {
                    continue;
                }
                const unsigned alpha = (source[col / 4] >> ((3 - col % 4) * 2)) & 3;
                if (alpha) {
                    dst[x + col] = __builtin_bswap16(alpha == 3 ? ink :
                        mix(__builtin_bswap16(dst[x + col]), ink, alpha));
                }
            }
        }
        x += advance;
    }
}

static void text_right(const strip_t *strip, int right, int y, size_tier_t size,
                       const char *text, uint16_t ink)
{
    text_at(strip, right - text_width(text, size), y, size, text, ink);
}

static void text_in(const strip_t *strip, box_t box, const char *caption, size_tier_t size, uint16_t ink)
{
    const int x = box.x + (box.w - text_width(caption, size)) / 2;
    const int y = box.y + (box.h - fonts[size].height) / 2;
    text_at(strip, x, y, size, caption, ink);
}

static void button(const strip_t *strip, box_t box, const char *caption,
                   size_tier_t size, uint16_t surface, uint16_t ink)
{
    rounded(strip, box, surface);
    text_in(strip, box, caption, size, ink);
}

static uint16_t mode_color(uint8_t mode)
{
    return mode == GROUP_MODE_M || mode == GROUP_MODE_MULTI ? MINT :
           mode == GROUP_MODE_TTL ? AMBER : MUTED;
}

static int level_count(const ui_model_t *model)
{
    return settings_power_limit(&model->settings, model->group + 1) / 10 + 1;
}

static uint16_t state_accent(const ui_model_t *model, const char **title, const char **subtitle)
{
    if (model->remote_panel && !model->remote_known) {
        *title = "C3 OFFLINE";
        *subtitle = "UART 115200";
        return AMBER;
    }
    if (model->remote_panel && model->control_locked) {
        *title = "LOCK";
        *subtitle = "HOLD TO UNLOCK";
        return AMBER;
    }
    if (model->rf.failed) {
        *title = "射频故障";
        *subtitle = model->rf.error[0] ? model->rf.error : "请重启设备";
        return RED;
    }
    if (!model->rf.ready) {
        *title = "射频启动中";
        *subtitle = "第一次启动约需一秒";
        return AMBER;
    }
    if (!model->settings.hotshoe) {
        *title = "热靴已关闭";
        *subtitle = "在设置中重新开启";
        return MUTED;
    }
    if (model->rf.fires && model->now_us - model->rf.last_fire_us < 700000) {
        *title = "已引闪";
        *subtitle = model->remote_panel ? "射频已发出" : "热靴同步 · 闪光已发出";
        return MINT;
    }
    *title = "热靴就绪";
    *subtitle = "等待相机快门";
    return MINT;
}

static void header(const strip_t *strip, const ui_model_t *model, bool home)
{
    if (!home) {
        button(strip, back_btn, "返回", SMALL, CARD, MUTED);
        return;
    }
    if (model->remote_panel) return;
    text_at(strip, 12, 8, LARGE, "神牛引闪", WHITE);
    char channel[8];
    snprintf(channel, sizeof(channel), "CH%02u", (unsigned)model->settings.channel);
    button(strip, ch_pill, channel, SMALL, CARD, MINT);
    button(strip, settings_btn, "设置", SMALL, CARD, MUTED);
}

static void status_card_render(const strip_t *strip, const ui_model_t *model)
{
    const char *title;
    const char *subtitle;
    const uint16_t accent = state_accent(model, &title, &subtitle);

    rounded(strip, status_card, CARD);
    fill(strip, (box_t){status_card.x, status_card.y + 8, 3, status_card.h - 16}, accent);
    if (model->remote_panel) {
        char channel[8];
        snprintf(channel, sizeof(channel), "CH%02u", (unsigned)model->settings.channel);
        text_at(strip, 24, 52, MEDIUM, "神牛引闪", WHITE);
        button(strip, panel_ch_pill, channel, SMALL, RAISED, MINT);
        button(strip, panel_settings_btn, "设置", SMALL, RAISED, WHITE);
    }
    text_at(strip, 26, model->remote_panel ? 81 : 54, model->remote_panel ? MEDIUM : LARGE,
            title, accent);

    char id[10];
    if (model->settings.radio_id) {
        snprintf(id, sizeof(id), "ID %02u", (unsigned)model->settings.radio_id);
    } else {
        snprintf(id, sizeof(id), "ID OFF");
    }
    button(strip, model->remote_panel ? panel_id_pill : id_pill, id, SMALL, RAISED,
           model->settings.radio_id ? MINT : MUTED);

    uint16_t sub_ink = MUTED;
    if (model->notice_active) {
        subtitle = model->notice;
        sub_ink = MINT;
    }
    text_at(strip, 26, model->remote_panel ? 104 : 84, SMALL, subtitle, sub_ink);
    if (model->remote_panel) return;

    char detail[64];
    if (model->remote_panel && model->supply_mv > 0) {
        snprintf(detail, sizeof(detail), "SYS %d.%02d V · X %lu",
                 model->supply_mv / 1000, model->supply_mv % 1000 / 10,
                 (unsigned long)model->rf.hotshoe_fires);
    } else if (model->rf.failed) {
        snprintf(detail, sizeof(detail), "CH%02u · 组 A-F", (unsigned)model->settings.channel);
    } else if (model->rf.hotshoe_fires) {
        snprintf(detail, sizeof(detail), "热靴触发 %lu 次 · 上次 %lu.%lums",
                 (unsigned long)model->rf.hotshoe_fires,
                 (unsigned long)(model->rf.last_hotshoe_latency_us / 1000),
                 (unsigned long)((model->rf.last_hotshoe_latency_us % 1000) / 100));
    } else {
        snprintf(detail, sizeof(detail), "热靴触发 0 次 · GPIO18");
    }
    text_at(strip, 26, 104, SMALL, detail, MUTED);
}

static void group_tile_render(const strip_t *strip, const ui_model_t *model, int index)
{
    const group_setting_t *group = &model->settings.groups[index];
    const box_t tile = group_tile(index);
    const uint16_t accent = mode_color(group->mode);
    const bool focus = model->remote_panel && model->group == index;
    rounded(strip, tile, focus ? RAISED : CARD);

    char letter[2] = {(char)('A' + index), 0};
    text_at(strip, tile.x + 7, tile.y + 4, LARGE, letter, accent);
    text_at(strip, tile.x + 30, tile.y + 9, SMALL,
            model->remote_panel && !model->remote_known ? "--" : settings_mode_label(group->mode), accent);
    if (model->remote_panel && !model->remote_known) {
        text_at(strip, tile.x + 7, tile.y + 32, SMALL, "等待", MUTED);
    } else if (group->mode == GROUP_MODE_OFF) {
        text_at(strip, tile.x + 7, tile.y + 32, SMALL, "不参与", MUTED);
    } else {
        text_at(strip, tile.x + 7, tile.y + 32, SMALL,
                settings_power_label(group->mode == GROUP_MODE_MULTI ? model->settings.multi.level : group->level), WHITE);
    }
}

static void home_page(const strip_t *strip, const ui_model_t *model)
{
    status_card_render(strip, model);
    for (int index = 0; index < GROUP_COUNT; ++index) {
        group_tile_render(strip, model, index);
    }

    const unsigned scope = model->settings.test_group;
    char label[10];
    snprintf(label, sizeof(label), "%c 组", (char)('A' + (scope ? scope - 1 : 0)));
    button(strip, scope_btn, scope ? label : "全部", MEDIUM, RAISED, MINT);
    const bool can_fire = !model->control_locked && model->rf.ready && !model->rf.burst_running && !model->rf.firing &&
                          (!scope || model->settings.groups[scope - 1].mode != GROUP_MODE_OFF);
    button(strip, test_btn, "试闪", LARGE, can_fire ? MINT : CARD, can_fire ? BG : MUTED);
    if (model->rf.burst_running) {
        button(strip, burst_btn, "停止", MEDIUM, AMBER, BG);
    } else {
        button(strip, burst_btn, "连拍", MEDIUM, CARD, MUTED);
    }
}

static void group_page(const strip_t *strip, const ui_model_t *model)
{
    char title[8];
    snprintf(title, sizeof(title), "%c 组", (char)('A' + model->group));
    text_at(strip, 12, 8, LARGE, title, WHITE);
    const receiver_model_t receiver = model->settings.receivers[model->group];
    const char *name = receiver ? settings_receiver_name(receiver) : "通用灯型";
    button(strip, receiver_btn, name, SMALL, RAISED, MINT);

    const group_setting_t *group = &model->settings.groups[model->group];
    static const char *const captions[] = {"手动", "TTL", "关闭", "Multi"};
    static const uint8_t modes[] = {GROUP_MODE_M, GROUP_MODE_TTL, GROUP_MODE_OFF, GROUP_MODE_MULTI};
    const bool multi_available = receiver == RECEIVER_AD200_PRO_II;
    for (int index = 0; index < (multi_available ? 4 : 3); ++index) {
        const bool selected = group->mode == modes[index];
        const bool blocked = (index == 1 && model->group > 2) ||
                             (index == 3 && !settings_can_multi(&model->settings, model->group + 1));
        const uint16_t surface = selected ? mode_color(group->mode) : CARD;
        const uint16_t ink = selected ? BG : blocked ? MUTED : WHITE;
        button(strip, mode_box(index, multi_available), captions[index], multi_available ? SMALL : MEDIUM,
               surface, ink);
    }

    if (group->mode == GROUP_MODE_MULTI) {
        char summary[40];
        snprintf(summary, sizeof(summary), "%s  /  %u 次  /  %u Hz",
                 settings_power_label(model->settings.multi.level),
                 (unsigned)model->settings.multi.count, (unsigned)model->settings.multi.hz);
        rounded(strip, (box_t){12, 116, 216, 105}, CARD);
        text_in(strip, (box_t){12, 127, 216, 32}, "AD200 Pro II", MEDIUM, MINT);
        text_in(strip, (box_t){12, 164, 216, 38}, summary, MEDIUM, WHITE);
        return;
    }

    const char *hint = group->mode == GROUP_MODE_M ? "手动功率 · 点选立即下发" :
                       group->mode == GROUP_MODE_TTL ? "TTL 固定档位 · 无相机测光" :
                       "关闭 · 该组不参与引闪";
    if (model->knob_edit) {
        char adjustment[26];
        snprintf(adjustment, sizeof(adjustment), "%s  按下确认", settings_power_label(model->knob_level));
        text_at(strip, 12, 100, SMALL, adjustment, MINT);
    } else {
        text_at(strip, 12, 100, SMALL, model->notice_active ? model->notice : hint, MUTED);
    }

    if (group->mode == GROUP_MODE_OFF) {
        rounded(strip, (box_t){12, 124, 216, 120}, CARD);
        text_in(strip, (box_t){12, 146, 216, 30}, "该组已关闭", LARGE, MUTED);
        text_in(strip, (box_t){12, 182, 216, 24}, "点上方“手动”启用", SMALL, MUTED);
        button(strip, (box_t){50, 210, 140, 26}, "重新启用", SMALL, RAISED, WHITE);
        return;
    }

    const int count = level_count(model);
    for (int index = 0; index < count; ++index) {
        const bool selected = attenuation_list[index] == (model->knob_edit ? model->knob_level : group->level);
        button(strip, level_cell(index), settings_power_label(attenuation_list[index]),
               MEDIUM, selected ? MINT : CARD, selected ? BG : WHITE);
    }
}

static void multi_page(const strip_t *strip, const ui_model_t *model)
{
    char title[16];
    snprintf(title, sizeof(title), "%c 组 Multi", (char)('A' + model->group));
    text_at(strip, 12, 8, LARGE, title, WHITE);
    static const char *const labels[] = {"功率", "次数", "频率"};
    const multi_setting_t draft = model->multi_edit;
    char count[8], hz[12], limit[22];
    snprintf(count, sizeof(count), "%u", (unsigned)draft.count);
    snprintf(hz, sizeof(hz), "%u Hz", (unsigned)draft.hz);
    const char *const values[] = {settings_power_label(draft.level), count, hz};
    for (int row = 0; row < 3; ++row) {
        const box_t card = multi_row(row);
        rounded(strip, card, CARD);
        text_at(strip, 20, card.y + 16, SMALL, labels[row], MUTED);
        text_in(strip, (box_t){55, card.y, 74, card.h}, values[row], MEDIUM, MINT);
        button(strip, multi_step(row, false), "-", MEDIUM, RAISED, WHITE);
        button(strip, multi_step(row, true), "+", MEDIUM, RAISED, WHITE);
    }
    snprintf(limit, sizeof(limit), "最多 %u 次", (unsigned)settings_multi_max_count(draft.level, draft.hz));
    text_at(strip, 12, 222, SMALL, model->notice_active ? model->notice : limit, MUTED);
    button(strip, multi_save_btn, "保存并启用", MEDIUM, MINT, BG);
}

static void receiver_page(const strip_t *strip, const ui_model_t *model)
{
    char title[20];
    snprintf(title, sizeof(title), "%c 组灯型", (char)('A' + model->group));
    text_at(strip, 12, 8, LARGE, title, WHITE);
    for (int index = 0; index < RECEIVER_COUNT; ++index) {
        const box_t row = receiver_row(index);
        const bool selected = index == model->settings.receivers[model->group];
        const uint16_t ink = selected ? BG : WHITE;
        const uint8_t limit = settings_receiver_power_limit(index);
        rounded(strip, row, selected ? MINT : CARD);
        text_at(strip, row.x + 10, row.y + 12, MEDIUM,
                index ? settings_receiver_name(index) : "通用灯型", ink);
        text_right(strip, row.x + row.w - 12, row.y + 14, SMALL, settings_power_label(limit), ink);
    }
    text_at(strip, 12, 278, SMALL, "右侧为最低功率", MUTED);
}

static void test_scope_page(const strip_t *strip, const ui_model_t *model)
{
    text_at(strip, 12, 8, LARGE, "试闪范围", WHITE);
    text_at(strip, 12, 45, SMALL, "选择后返回首页试闪", MUTED);
    for (int group = 0; group <= GROUP_COUNT; ++group) {
        const char letter[] = {(char)('A' + (group ? group - 1 : 0)), 0};
        const bool selected = group == model->settings.test_group;
        const bool unavailable = group && model->settings.groups[group - 1].mode == GROUP_MODE_OFF;
        button(strip, scope_cell(group), group ? letter : "全部", MEDIUM,
               selected ? MINT : CARD, selected ? BG : unavailable ? MUTED : WHITE);
    }
}

static void burst_page(const strip_t *strip, const ui_model_t *model)
{
    text_at(strip, 12, 8, LARGE, "连拍设置", WHITE);
    text_at(strip, 12, 40, SMALL, "按固定间隔触发多次试闪", MUTED);

    rounded(strip, burst_count_card(), CARD);
    text_at(strip, 24, 74, SMALL, "次数", MUTED);
    char value[12];
    snprintf(value, sizeof(value), "%u", (unsigned)model->burst_count);
    text_in(strip, (box_t){84, 68, 56, 36}, value, LARGE, MINT);
    button(strip, burst_minus(), "-", MEDIUM, RAISED, WHITE);
    button(strip, burst_plus(), "+", MEDIUM, RAISED, WHITE);

    rounded(strip, burst_interval_card(), CARD);
    text_at(strip, 24, 142, SMALL, "间隔", MUTED);
    snprintf(value, sizeof(value), "%u.%us", (unsigned)(model->burst_interval_ms / 1000),
             (unsigned)((model->burst_interval_ms % 1000) / 100));
    text_in(strip, (box_t){78, 136, 68, 36}, value, LARGE, MINT);
    button(strip, burst_int_minus(), "-", MEDIUM, RAISED, WHITE);
    button(strip, burst_int_plus(), "+", MEDIUM, RAISED, WHITE);

    char summary[48];
    snprintf(summary, sizeof(summary), "共 %u 次，间隔 %u ms",
             (unsigned)model->burst_count, (unsigned)model->burst_interval_ms);
    text_at(strip, 12, 198, SMALL, summary, MUTED);

    if (model->rf.burst_running) {
        button(strip, burst_start_btn(), "停止连拍", LARGE, AMBER, BG);
    } else if (settings_multi_group(&model->settings)) {
        button(strip, burst_start_btn(), "Multi 已启用", MEDIUM, CARD, MUTED);
    } else {
        button(strip, burst_start_btn(), "开始连拍", LARGE,
               model->rf.ready ? MINT : CARD, model->rf.ready ? BG : MUTED);
    }
    text_at(strip, 12, 292, SMALL, "连拍期间热靴仍可触发", MUTED);
}

static void settings_page(const strip_t *strip, const ui_model_t *model)
{
    text_at(strip, 12, 8, LARGE, "设置", WHITE);

    static const char *const labels[] = {
        "频道", "识别号", "触发序列", "热靴触发", "同步间隔", "屏幕亮度", "开机下发", "恢复默认",
    };
    static const char *const brightness[] = {"低", "中", "高"};
    static const char *const panel_labels[] = {"SYS V", "LOCK", "刷新"};
    for (int row = 0; row < 8; ++row) {
        rounded(strip, settings_row(row), CARD);
        text_at(strip, 22, settings_row(row).y + 7, SMALL,
                model->remote_panel && row >= 5 ? panel_labels[row - 5] : labels[row], WHITE);
        char value[16];
        uint16_t ink = MUTED;
        switch (row) {
        case 0:
            snprintf(value, sizeof(value), "CH%02u", (unsigned)model->settings.channel);
            ink = MINT;
            break;
        case 1:
            if (model->settings.radio_id) {
                snprintf(value, sizeof(value), "%02u", (unsigned)model->settings.radio_id);
            } else {
                snprintf(value, sizeof(value), "OFF");
            }
            ink = model->settings.radio_id ? MINT : MUTED;
            break;
        case 2:
            snprintf(value, sizeof(value), "%s", model->settings.full_sequence ? "兼容" : "快速");
            ink = model->settings.full_sequence ? AMBER : MINT;
            break;
        case 3:
            snprintf(value, sizeof(value), "%s", model->settings.hotshoe ? "开" : "关");
            ink = model->settings.hotshoe ? MINT : MUTED;
            break;
        case 4:
            snprintf(value, sizeof(value), "%u ms", (unsigned)model->settings.sync_gap_ms);
            break;
        case 5:
            if (!model->remote_panel) {
                snprintf(value, sizeof(value), "%s", brightness[model->settings.brightness]);
            } else if (model->supply_mv > 0) {
                snprintf(value, sizeof(value), "%d.%02d V",
                         model->supply_mv / 1000, model->supply_mv % 1000 / 10);
            } else {
                snprintf(value, sizeof(value), "--");
            }
            break;
        case 6:
            if (model->remote_panel) {
                snprintf(value, sizeof(value), "%s", model->control_locked ? "ON" : "OFF");
                ink = model->control_locked ? AMBER : MUTED;
            } else {
                snprintf(value, sizeof(value), "%s", model->settings.boot_apply_power ? "开" : "关");
                ink = model->settings.boot_apply_power ? MINT : MUTED;
            }
            break;
        default:
            snprintf(value, sizeof(value), ">");
            ink = model->remote_panel ? MINT : RED;
            break;
        }
        text_right(strip, 216, settings_row(row).y + 7, SMALL, value, ink);
    }
}

static void id_page(const strip_t *strip, const ui_model_t *model)
{
    text_at(strip, 12, 8, LARGE, "识别号", WHITE);

    rounded(strip, id_display, CARD);
    text_at(strip, id_display.x + 12, id_display.y + 6, SMALL, "无线 ID", MUTED);
    char value[8];
    if (model->id_digits == 0) {
        if (model->settings.radio_id) {
            snprintf(value, sizeof(value), "%02u", (unsigned)model->settings.radio_id);
        } else {
            snprintf(value, sizeof(value), "OFF");
        }
    } else if (model->id_entry == 0) {
        snprintf(value, sizeof(value), "OFF");
    } else {
        snprintf(value, sizeof(value), "%02u", (unsigned)model->id_entry);
    }
    text_in(strip, (box_t){id_display.x, id_display.y + 20, id_display.w, 30},
            value, LARGE, MINT);

    static const char *const keys[] = {
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "OFF", "0", "←",
    };
    for (int index = 0; index < 12; ++index) {
        const bool off_key = index == 9;
        button(strip, id_key(index), keys[index], off_key ? SMALL : MEDIUM, CARD,
               off_key ? AMBER : WHITE);
    }
    button(strip, id_confirm_btn, "确定", MEDIUM, MINT, BG);
    text_at(strip, 12, 298, SMALL, "0 = OFF，灯体也要设同一 ID", MUTED);
}

static void channel_page(const strip_t *strip, const ui_model_t *model)
{
    text_at(strip, 12, 8, LARGE, "频道", WHITE);
    text_at(strip, 12, 40, SMALL, "灯体也要设为同一频道", MUTED);

    rounded(strip, (box_t){60, 76, 120, 82}, CARD);
    text_at(strip, 78, 86, SMALL, "CH", MUTED);
    char value[8];
    const unsigned selected_channel = model->knob_edit ? model->knob_channel : model->settings.channel;
    snprintf(value, sizeof(value), "%02u", selected_channel);
    text_in(strip, (box_t){60, 104, 120, 46}, value, LARGE, MINT);

    button(strip, channel_minus(), "-", LARGE, RAISED, WHITE);
    button(strip, channel_plus(), "+", LARGE, RAISED, WHITE);
    static const uint8_t presets[] = {8, 14, 22, 30};
    for (int index = 0; index < 4; ++index) {
        char label[8];
        snprintf(label, sizeof(label), "%u", (unsigned)presets[index]);
        const bool current = presets[index] == selected_channel;
        button(strip, channel_preset(index), label, MEDIUM, current ? MINT : CARD,
               current ? BG : WHITE);
    }
}

static void reset_page(const strip_t *strip)
{
    text_at(strip, 12, 8, LARGE, "恢复默认", WHITE);
    text_at(strip, 12, 76, LARGE, "恢复出厂设置？", WHITE);
    text_at(strip, 12, 120, SMALL, "频道 CH14，A/B 手动 1/128", MUTED);
    text_at(strip, 12, 140, SMALL, "C-F 关闭，热靴开启，亮度高", MUTED);
    button(strip, (box_t){12, 200, 100, 44}, "取消", MEDIUM, CARD, WHITE);
    button(strip, (box_t){128, 200, 100, 44}, "恢复", MEDIUM, RED, BG);
}

void ui_render_strip(const ui_model_t *model, int top, uint16_t *pixels)
{
    const strip_t strip = {top, pixels};
    fill(&strip, (box_t){0, top, UI_WIDTH, UI_STRIP}, BG);
    header(&strip, model, model->page == PAGE_HOME);
    switch (model->page) {
    case PAGE_HOME:
        home_page(&strip, model);
        break;
    case PAGE_GROUP:
        group_page(&strip, model);
        break;
    case PAGE_BURST:
        burst_page(&strip, model);
        break;
    case PAGE_SETTINGS:
        settings_page(&strip, model);
        break;
    case PAGE_CHANNEL:
        channel_page(&strip, model);
        break;
    case PAGE_RESET:
        reset_page(&strip);
        break;
    case PAGE_MULTI:
        multi_page(&strip, model);
        break;
    case PAGE_TEST_SCOPE:
        test_scope_page(&strip, model);
        break;
    case PAGE_ID:
        id_page(&strip, model);
        break;
    case PAGE_RECEIVER:
        receiver_page(&strip, model);
        break;
    }
    if (model->remote_panel && model->notice_active && model->page != PAGE_HOME &&
        model->page != PAGE_GROUP) {
        const box_t toast = {0, 303, UI_WIDTH, 17};
        fill(&strip, toast, CARD);
        text_in(&strip, toast, model->notice, SMALL, MINT);
    }
}

void ui_render_splash(int top, uint16_t *pixels)
{
    const strip_t strip = {top, pixels};
    fill(&strip, (box_t){0, top, UI_WIDTH, UI_STRIP}, BG);
    if (top < 140) {
        fill(&strip, (box_t){12, 128, 216, 2}, MINT);
    }
    text_at(&strip, 26, 132, LARGE, "神牛引闪", WHITE);
    text_at(&strip, 26, 168, SMALL, "CH14 · 热靴同步", MUTED);
    text_in(&strip, (box_t){12, 220, 216, 28}, "正在启动", SMALL, MINT);
}

ui_event_t ui_view_touch(const ui_model_t *model, int x, int y)
{
    const box_t back_hit = model->remote_panel ? (box_t){170, 0, UI_WIDTH - 170, 44} : back_btn;
    if (model->page != PAGE_HOME && contains(back_hit, x, y)) {
        return (ui_event_t){ACT_BACK, 0};
    }

    switch (model->page) {
    case PAGE_HOME:
        if (contains(model->remote_panel ? panel_ch_pill : ch_pill, x, y)) {
            return (ui_event_t){ACT_CHANNEL_OPEN, 0};
        }
        if (contains(model->remote_panel ? panel_settings_btn : settings_btn, x, y)) {
            return (ui_event_t){ACT_SETTINGS_OPEN, 0};
        }
        if (contains(model->remote_panel ? panel_id_pill : id_pill, x, y)) {
            return (ui_event_t){ACT_ID_OPEN, 0};
        }
        for (int index = 0; index < GROUP_COUNT; ++index) {
            if (contains(group_tile(index), x, y)) {
                return (ui_event_t){ACT_GROUP_SELECT, index};
            }
        }
        if (contains(scope_btn, x, y)) {
            return (ui_event_t){ACT_TEST_SCOPE_OPEN, 0};
        }
        if (contains(test_btn, x, y)) {
            return (ui_event_t){ACT_TEST, 0};
        }
        if (contains(burst_btn, x, y)) {
            return (ui_event_t){model->rf.burst_running ? ACT_BURST_STOP : ACT_BURST_OPEN, 0};
        }
        break;

    case PAGE_GROUP: {
        const group_setting_t *group = &model->settings.groups[model->group];
        const bool multi_available = model->settings.receivers[model->group] == RECEIVER_AD200_PRO_II;
        if (contains(receiver_btn, x, y)) {
            return (ui_event_t){ACT_RECEIVER_OPEN, 0};
        }
        if (contains(mode_box(0, multi_available), x, y)) {
            return (ui_event_t){ACT_MODE_M, 0};
        }
        if (contains(mode_box(1, multi_available), x, y)) {
            return (ui_event_t){ACT_MODE_TTL, 0};
        }
        if (contains(mode_box(2, multi_available), x, y)) {
            return (ui_event_t){ACT_MODE_OFF, 0};
        }
        if (multi_available && contains(mode_box(3, true), x, y)) {
            return (ui_event_t){ACT_MULTI_OPEN, 0};
        }
        if (group->mode == GROUP_MODE_MULTI) break;
        if (group->mode == GROUP_MODE_OFF) {
            if (contains((box_t){50, 210, 140, 26}, x, y)) {
                return (ui_event_t){ACT_MODE_M, 0};
            }
            break;
        }
        for (int index = 0; index < level_count(model); ++index) {
            if (contains(level_cell(index), x, y)) {
                return (ui_event_t){ACT_LEVEL_SELECT, index};
            }
        }
        break;
    }

    case PAGE_RECEIVER:
        for (int index = 0; index < RECEIVER_COUNT; ++index) {
            if (contains(receiver_row(index), x, y)) return (ui_event_t){ACT_RECEIVER_SET, index};
        }
        break;

    case PAGE_MULTI:
        for (int row = 0; row < 3; ++row) {
            if (contains(multi_step(row, false), x, y)) return (ui_event_t){ACT_MULTI_STEP, -row - 1};
            if (contains(multi_step(row, true), x, y)) return (ui_event_t){ACT_MULTI_STEP, row + 1};
        }
        if (contains(multi_save_btn, x, y)) return (ui_event_t){ACT_MULTI_SAVE, 0};
        break;

    case PAGE_TEST_SCOPE:
        for (int group = 0; group <= GROUP_COUNT; ++group) {
            if ((!group || model->settings.groups[group - 1].mode != GROUP_MODE_OFF) &&
                contains(scope_cell(group), x, y)) return (ui_event_t){ACT_TEST_SCOPE_SET, group};
        }
        break;

    case PAGE_BURST:
        if (contains(burst_minus(), x, y)) {
            return (ui_event_t){ACT_BURST_MINUS, 0};
        }
        if (contains(burst_plus(), x, y)) {
            return (ui_event_t){ACT_BURST_PLUS, 0};
        }
        if (contains(burst_int_minus(), x, y)) {
            return (ui_event_t){ACT_BURST_INT_MINUS, 0};
        }
        if (contains(burst_int_plus(), x, y)) {
            return (ui_event_t){ACT_BURST_INT_PLUS, 0};
        }
        if (contains(burst_start_btn(), x, y)) {
            return (ui_event_t){model->rf.burst_running ? ACT_BURST_STOP : ACT_BURST_START, 0};
        }
        break;

    case PAGE_SETTINGS:
        for (int row = 0; row < 8; ++row) {
            if (!contains(settings_row(row), x, y)) {
                continue;
            }
            switch (row) {
            case 0: return (ui_event_t){ACT_CHANNEL_OPEN, 1};
            case 1: return (ui_event_t){ACT_ID_OPEN, 0};
            case 2: return (ui_event_t){ACT_SEQ_TOGGLE, 0};
            case 3: return (ui_event_t){ACT_HS_TOGGLE, 0};
            case 4: return (ui_event_t){ACT_GAP_CYCLE, 0};
            case 5: return (ui_event_t){ACT_BRIGHTNESS_CYCLE, 0};
            case 6: return (ui_event_t){ACT_BOOT_POWER_TOGGLE, 0};
            default: return (ui_event_t){ACT_RESET_OPEN, 0};
            }
        }
        break;

    case PAGE_ID:
        for (int index = 0; index < 12; ++index) {
            if (!contains(id_key(index), x, y)) {
                continue;
            }
            if (index == 9) return (ui_event_t){ACT_ID_OFF, 0};
            if (index == 10) return (ui_event_t){ACT_ID_DIGIT, 0};
            if (index == 11) return (ui_event_t){ACT_ID_BACKSPACE, 0};
            return (ui_event_t){ACT_ID_DIGIT, index + 1};
        }
        if (contains(id_confirm_btn, x, y)) return (ui_event_t){ACT_ID_CONFIRM, 0};
        break;

    case PAGE_CHANNEL:
        if (contains(channel_minus(), x, y)) {
            return (ui_event_t){ACT_CH_MINUS, 0};
        }
        if (contains(channel_plus(), x, y)) {
            return (ui_event_t){ACT_CH_PLUS, 0};
        }
        for (int index = 0; index < 4; ++index) {
            if (contains(channel_preset(index), x, y)) {
                static const uint8_t presets[] = {8, 14, 22, 30};
                return (ui_event_t){ACT_CH_SET, presets[index]};
            }
        }
        break;

    case PAGE_RESET:
        if (contains((box_t){12, 200, 100, 44}, x, y)) {
            return (ui_event_t){ACT_BACK, 0};
        }
        if (contains((box_t){128, 200, 100, 44}, x, y)) {
            return (ui_event_t){ACT_RESET_CONFIRM, 0};
        }
        break;
    }
    return (ui_event_t){ACT_NONE, 0};
}

ui_event_t ui_view_gesture(const ui_model_t *model, int x0, int y0, int x1, int y1)
{
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    const ui_event_t start = ui_view_touch(model, x0, y0);
    if ((dx >= 36 || dx <= -36) && dy >= -34 && dy <= 34) {
        int group = -1;
        if (model->page == PAGE_GROUP && start.action != ACT_BACK) {
            group = model->group;
        } else if (model->page == PAGE_HOME && start.action == ACT_GROUP_SELECT) {
            group = start.arg;
        }
        if (group >= 0) {
            group += dx < 0 ? 1 : -1;
            if (group >= 0 && group < GROUP_COUNT) return (ui_event_t){ACT_GROUP_SELECT, group};
        }
        return (ui_event_t){ACT_NONE, 0};
    }
    if (dx > 18 || dx < -18 || dy > 18 || dy < -18) return (ui_event_t){ACT_NONE, 0};
    const ui_event_t end = ui_view_touch(model, x1, y1);
    return start.action == end.action && start.arg == end.arg ? end : (ui_event_t){ACT_NONE, 0};
}
