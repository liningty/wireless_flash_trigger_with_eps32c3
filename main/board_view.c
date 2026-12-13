#include "board_view.h"

#include <stddef.h>
#include <stdio.h>

#include "board_font.h"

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

static const box_t tabs[] = {{12, 45, 70, 35}, {85, 45, 70, 35}, {158, 45, 70, 35}};
static const box_t channel = {147, 99, 72, 53};
static const box_t delays[] = {
    {12, 189, 51, 38}, {67, 189, 51, 38}, {122, 189, 51, 38}, {177, 189, 51, 38},
};
static const box_t arm = {12, 234, 79, 41};
static const box_t fire = {98, 234, 130, 41};
static const box_t small_lock = {150, 249, 78, 28};
static const box_t check_lamps[] = {{12, 199, 105, 43}, {123, 199, 105, 43}};
static const int row_y[] = {90, 139, 188};

static box_t row_decrease(int row) { return (box_t){90, row_y[row] + 3, 39, 37}; }
static box_t row_increase(int row) { return (box_t){186, row_y[row] + 3, 39, 37}; }

static bool contains(box_t box, int x, int y)
{
    return x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
}

static bool armed(const trigger_status_t *state)
{
    return state->phase != TRIGGER_LOCKED && state->phase != TRIGGER_FAULT;
}

board_control_t board_touch_control(board_page_t page, const trigger_status_t *state, int x, int y)
{
    for (unsigned i = 0; i < sizeof(tabs) / sizeof(tabs[0]); ++i) {
        if (contains(tabs[i], x, y)) {
            return BOARD_TAB_FLASH + i;
        }
    }
    if (page == BOARD_FLASH) {
        if (!state->wired && contains(channel, x, y)) {
            return BOARD_CHANNEL;
        }
        for (unsigned i = 0; i < sizeof(delays) / sizeof(delays[0]); ++i) {
            if (contains(delays[i], x, y)) {
                return BOARD_DELAY_0 + i;
            }
        }
        if (state->phase != TRIGGER_FAULT && contains(arm, x, y)) {
            return BOARD_LOCK;
        }
        if (state->phase == TRIGGER_READY && contains(fire, x, y)) {
            return BOARD_FIRE;
        }
        return BOARD_NO_CONTROL;
    }
    if (armed(state) && contains(small_lock, x, y)) {
        return BOARD_LOCK;
    }
    if (page == BOARD_PAIR) {
        for (unsigned i = 0; i < sizeof(check_lamps) / sizeof(check_lamps[0]); ++i) {
            if (contains(check_lamps[i], x, y)) {
                return BOARD_TEST_A + i;
            }
        }
    }
    const int rows = page == BOARD_SETUP ? 3 : state->wired ? 0 : 2;
    for (int row = 0; row < rows; ++row) {
        if (contains(row_decrease(row), x, y)) {
            return BOARD_ROW1_LESS + 2 * row;
        }
        if (contains(row_increase(row), x, y)) {
            return BOARD_ROW1_MORE + 2 * row;
        }
    }
    return BOARD_NO_CONTROL;
}

static void fill(const strip_t *strip, box_t box, uint16_t color)
{
    const int top = box.y > strip->top ? box.y : strip->top;
    const int end = box.y + box.h;
    const int bottom = end < strip->top + BOARD_STRIP ? end : strip->top + BOARD_STRIP;
    const uint16_t wire = __builtin_bswap16(color);
    for (int y = top; y < bottom; ++y) {
        uint16_t *dst = strip->pixels + (y - strip->top) * BOARD_WIDTH + box.x;
        for (int x = 0; x < box.w; ++x) {
            dst[x] = wire;
        }
    }
}

static void rounded(const strip_t *strip, box_t box, uint16_t color)
{
    static const uint8_t corners[] = {4, 2, 1, 1};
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
        code = ((code & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63);
        s += 2;
    } else if (code >= 0xc0 && code < 0xe0 && s[0]) {
        code = ((code & 31) << 6) | (s[0] & 63);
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
    if (y >= strip->top + BOARD_STRIP || y + font->height <= strip->top) {
        return;
    }
    for (; *text && x < BOARD_WIDTH;) {
        const uint8_t *bitmap = glyph(font, utf8_next(&text));
        const int advance = *bitmap++;
        for (int row = 0; row < font->height; ++row) {
            if (y + row < strip->top || y + row >= strip->top + BOARD_STRIP) {
                continue;
            }
            uint16_t *dst = strip->pixels + (y + row - strip->top) * BOARD_WIDTH;
            const uint8_t *source = bitmap + row * font->stride;
            for (int col = 0; col < font->width && x + col < BOARD_WIDTH; ++col) {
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

static void footer(const strip_t *strip, const panel_network_t *network)
{
    fill(strip, (box_t){12, 280, 216, 1}, DIVIDE);
    if (network->ssid[0]) {
        text_at(strip, 12, 284, SMALL, "热点", MUTED);
        text_at(strip, 44, 284, SMALL, network->ssid, WHITE);
        text_at(strip, 12, 301, SMALL, "密码", MUTED);
        text_at(strip, 44, 301, SMALL, network->password, WHITE);
        text_at(strip, 145, 301, SMALL, "192.168.4.1", MUTED);
    } else {
        text_at(strip, 12, 284, SMALL, "热点未启动", MUTED);
    }
}

static void flash_page(const strip_t *strip, const board_screen_t *screen)
{
    const trigger_status_t *state = &screen->trigger;
    static const char *const labels[] = {"已锁定", "可引闪", "倒计时", "正在引闪", "回电等待", "输出故障"};
    static const char *const delay_labels[] = {"立即", "1秒", "3秒", "5秒"};
    const bool unlocked = armed(state);
    const uint16_t accent = state->phase == TRIGGER_READY ? MINT : state->phase == TRIGGER_FAULT ? RED : unlocked ? AMBER : WHITE;
    char detail[28], count[28];
    if (unlocked && state->phase != TRIGGER_PULSE) {
        snprintf(detail, sizeof(detail), "剩余 %lu 秒", (unsigned long)((state->remaining_ms + 999) / 1000));
    } else {
        snprintf(detail, sizeof(detail), "%s",
                 state->phase == TRIGGER_PULSE ? "同步输出" : state->phase == TRIGGER_FAULT ? "检查接线" : "点击解锁");
    }
    snprintf(count, sizeof(count), "%lu 次触发", (unsigned long)state->pulses);
    rounded(strip, (box_t){12, 89, 216, 74}, CARD);
    fill(strip, (box_t){20, 102, 3, 27}, accent);
    text_at(strip, 30, 100, LARGE, labels[state->phase], accent);
    text_at(strip, 30, 135, SMALL, detail, MUTED);
    if (!state->wired) {
        char ch[8];
        snprintf(ch, sizeof(ch), "CH %02u", (unsigned)screen->settings.channel);
        rounded(strip, channel, RAISED);
        text_in(strip, (box_t){channel.x, channel.y + 4, channel.w, 17}, "频道", SMALL, MUTED);
        text_in(strip, (box_t){channel.x, channel.y + 23, channel.w, 23}, ch, MEDIUM, MINT);
    }
    text_at(strip, 12, 168, SMALL, "触发延时", MUTED);
    text_at(strip, 228 - text_width(count, SMALL), 168, SMALL, count, MUTED);
    for (unsigned i = 0; i < sizeof(delays) / sizeof(delays[0]); ++i) {
        const bool selected = i == screen->delay_index;
        button(strip, delays[i], delay_labels[i], MEDIUM, selected ? RAISED : CARD, selected ? MINT : MUTED);
    }
    button(strip, arm, unlocked ? "锁定" : "解锁", MEDIUM, RAISED, unlocked ? AMBER : WHITE);
    const bool ready = state->phase == TRIGGER_READY;
    button(strip, fire, "单次试闪", MEDIUM, ready ? MINT : CARD, ready ? BG : MUTED);
}

static void stepper(const strip_t *strip, int row, const char *label, const char *value)
{
    rounded(strip, (box_t){12, row_y[row], 216, 43}, CARD);
    text_at(strip, 21, row_y[row] + 13, SMALL, label, MUTED);
    button(strip, row_decrease(row), "-", MEDIUM, RAISED, WHITE);
    text_in(strip, (box_t){130, row_y[row], 55, 43}, value, MEDIUM, MINT);
    button(strip, row_increase(row), "+", MEDIUM, RAISED, WHITE);
}

static void preferences(const strip_t *strip, const board_screen_t *screen)
{
    const flash_settings_t *values = &screen->settings;
    const bool wired = screen->trigger.wired;
    char field[16];
    const char *hint;
    if (screen->page == BOARD_SETUP) {
        snprintf(field, sizeof(field), "1/%u", 1U << values->power_a);
        stepper(strip, 0, "A组功率", field);
        snprintf(field, sizeof(field), "1/%u", 1U << values->power_b);
        stepper(strip, 1, "B组功率", field);
        snprintf(field, sizeof(field), "%u秒", (unsigned)values->delay);
        stepper(strip, 2, "默认延时", values->delay ? field : "立即");
        text_at(strip, 12, 233, SMALL, "最低 A 1/256  B 1/128", MUTED);
        hint = wired ? "在灯体上调功率" : "在 X2T 或灯上调功率";
    } else {
        if (wired) {
            rounded(strip, (box_t){12, 90, 216, 85}, CARD);
            text_at(strip, 22, 102, MEDIUM, "双路有线同步", WHITE);
            text_at(strip, 22, 143, SMALL, "接好同步线后逐灯试闪", MUTED);
        } else {
            snprintf(field, sizeof(field), "%02u", (unsigned)values->channel);
            stepper(strip, 0, "频道", field);
            snprintf(field, sizeof(field), "%02u", (unsigned)values->radio_id);
            stepper(strip, 1, "无线 ID", values->radio_id ? field : "关闭");
        }
        text_at(strip, 12, 182, SMALL, "单灯实测记录", MUTED);
        const uint8_t checked = values->confirmed;
        button(strip, check_lamps[0], checked & 1 ? "A 已验证" : "A 待验证",
               SMALL, checked & 1 ? RAISED : CARD, checked & 1 ? MINT : MUTED);
        button(strip, check_lamps[1], checked & 2 ? "B 已验证" : "B 待验证",
               SMALL, checked & 2 ? RAISED : CARD, checked & 2 ? MINT : MUTED);
        hint = wired ? "验证后点击记录" : "X2T 与灯用同频道";
    }
    static const char *const notices[] = {NULL, "已保存", "仅本次有效", "保存失败", "设置已更新"};
    const char *message = notices[screen->notice];
    const uint16_t color = screen->notice == BOARD_SAVE_FAILED ? RED : message ? MINT : MUTED;
    const bool unlocked = armed(&screen->trigger);
    if (!unlocked || message) {
        text_at(strip, 12, 254, SMALL, message ? message : hint, color);
    }
    if (unlocked) {
        button(strip, small_lock, "锁定", SMALL, RAISED, AMBER);
    }
}

void board_render_strip(const board_screen_t *screen, int top, uint16_t *pixels)
{
    const strip_t strip = {top, pixels};
    fill(&strip, (box_t){0, top, BOARD_WIDTH, BOARD_STRIP}, BG);
    text_at(&strip, 12, 8, LARGE, "引闪控制台", WHITE);
    button(&strip, (box_t){154, 10, 74, 25}, screen->trigger.dry_run ? "模拟" :
           screen->trigger.wired ? "有线" : "无线", SMALL, CARD, MINT);
    static const char *const captions[] = {"引闪", "配对", "设置"};
    for (unsigned i = 0; i < sizeof(tabs) / sizeof(tabs[0]); ++i) {
        const bool selected = i == screen->page;
        button(&strip, tabs[i], captions[i], MEDIUM, selected ? MINT : CARD, selected ? BG : MUTED);
    }
    if (screen->page == BOARD_FLASH) {
        flash_page(&strip, screen);
    } else {
        preferences(&strip, screen);
    }
    footer(&strip, screen->network);
}

static const box_t direct_groups = {12, 79, 216, 49};
static const box_t direct_model = {12, 134, 216, 39};
static const box_t direct_more = {12, 182, 46, 43};
static const box_t direct_less = {182, 182, 46, 43};
static const box_t direct_apply = {12, 233, 216, 36};
static const box_t direct_lock = {12, 276, 80, 37};
static const box_t direct_fire = {99, 276, 129, 37};

static box_t direct_group(unsigned group)
{
    return (box_t){12 + 44 * (int)group, 80, 40, 47};
}

direct_control_t board_direct_gesture(unsigned group, int x0, int y0, int x1, int y1)
{
    const int dx = x1 - x0;
    const int dy = y1 - y0;
    if (contains(direct_groups, x0, y0) && dy >= -35 && dy <= 35) {
        if (dx <= -34 && group < 4) return DIRECT_GROUP_A + group + 1;
        if (dx >= 34 && group > 0) return DIRECT_GROUP_A + group - 1;
    }
    if (dx > 16 || dx < -16 || dy > 16 || dy < -16) return DIRECT_NONE;
    for (unsigned i = 0; i < 5; ++i) {
        const box_t box = direct_group(i);
        if (contains(box, x0, y0) && contains(box, x1, y1)) return DIRECT_GROUP_A + i;
    }
    const box_t controls[] = {direct_model, direct_more, direct_less, direct_apply, direct_lock, direct_fire};
    for (unsigned i = 0; i < sizeof(controls) / sizeof(controls[0]); ++i) {
        if (contains(controls[i], x0, y0) && contains(controls[i], x1, y1)) return DIRECT_MODEL + i;
    }
    return DIRECT_NONE;
}

void board_render_direct(const void *state, int top, uint16_t *pixels)
{
    const direct_screen_t *screen = state;
    const strip_t strip = {top, pixels};
    fill(&strip, (box_t){0, top, BOARD_WIDTH, BOARD_STRIP}, BG);
    text_at(&strip, 12, 8, LARGE, "无线引闪", WHITE);
    text_at(&strip, 12, 40, SMALL, "CH 14 / ID OFF", MINT);
    if (screen->notice) text_at(&strip, 12, 59, SMALL, screen->notice, AMBER);

    for (unsigned i = 0; i < 5; ++i) {
        const char label[] = {(char)('A' + i), 0};
        const bool active = screen->group == i;
        button(&strip, direct_group(i), label, MEDIUM, active ? MINT : CARD, active ? BG : WHITE);
    }
    button(&strip, direct_model, screen->model, SMALL, CARD, MUTED);
    button(&strip, direct_more, "+", LARGE, RAISED, MINT);
    button(&strip, direct_less, "-", LARGE, RAISED, MINT);
    char label[14];
    snprintf(label, sizeof(label), "1/%u", 1u << (screen->stop <= 9 ? screen->stop : 9));
    text_in(&strip, (box_t){61, 182, 118, 43}, label, LARGE, WHITE);
    button(&strip, direct_apply, "设置功率", MEDIUM, RAISED, MINT);
    button(&strip, direct_lock, screen->armed ? "锁定" : "解锁", MEDIUM, CARD, AMBER);
    button(&strip, direct_fire, "试闪", MEDIUM, screen->armed ? MINT : CARD,
           screen->armed ? BG : MUTED);
}
