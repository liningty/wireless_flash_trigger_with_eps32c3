#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "godox_property.h"
#include "nvs.h"
#include "ui_view.h"

static unsigned char legacy[22] = {
    1, 60, 2, 30, 0, 70, 0, 70, 0, 70, 0, 70,
    14, 1, 1, 5, 1, 4, 0xf4, 1, 0, 0xff,
};
static unsigned char stored[sizeof(settings_t)];
static unsigned char previous[28];
static size_t previous_size;
static bool has_profile;
static bool fail_commit;
static settings_t presets[LIGHTING_PRESET_COUNT];
static bool has_preset[LIGHTING_PRESET_COUNT];

static int preset_slot(const char *key)
{
    if (strncmp(key, "lighting_", 9) != 0 || key[9] < '1' ||
        key[9] >= '1' + LIGHTING_PRESET_COUNT || key[10]) return -1;
    return key[9] - '1';
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *size)
{
    (void)handle;
    const int slot = preset_slot(key);
    if (slot >= 0) {
        if (!has_preset[slot] || *size < sizeof(presets[slot])) return ESP_FAIL;
        memcpy(out, &presets[slot], sizeof(presets[slot]));
        *size = sizeof(presets[slot]);
        return ESP_OK;
    }
    const bool v3 = strcmp(key, "profile_v3") == 0;
    const bool v2 = strcmp(key, "profile_v2") == 0;
    if (v3 && !has_profile) return ESP_FAIL;
    const size_t length = v3 ? sizeof(stored) : v2 ? previous_size : sizeof(legacy);
    if (!length || *size < length) return ESP_FAIL;
    memcpy(out, v3 ? stored : v2 ? previous : legacy, length);
    *size = length;
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length)
{
    (void)handle;
    const int slot = preset_slot(key);
    if (slot >= 0) {
        assert(length == sizeof(presets[slot]));
        if (!fail_commit) {
            memcpy(&presets[slot], value, length);
            has_preset[slot] = true;
        }
        return ESP_OK;
    }
    assert(strcmp(key, "profile_v3") == 0 && length == sizeof(stored));
    if (!fail_commit) {
        memcpy(stored, value, length);
        has_profile = true;
    }
    return ESP_OK;
}

esp_err_t nvs_commit(nvs_handle_t handle)
{
    (void)handle;
    return fail_commit ? ESP_FAIL : ESP_OK;
}

static void check_profile(void)
{
    assert(settings_init() == ESP_OK);
    settings_snapshot_t before = settings_get();
    assert(before.persistent && before.values.channel == 14 && before.values.brightness == 1);
    assert(before.values.groups[0].level == 60 && before.values.groups[1].mode == GROUP_MODE_TTL);
    assert(before.values.sync_gap_ms == 5 && before.values.burst_count == 4);
    assert(before.values.multi.count == 3 && before.values.test_group == 0);
    assert(before.values.radio_id == 0);
    assert(before.values.receivers[0] == RECEIVER_V860_II);
    assert(before.values.receivers[1] == RECEIVER_AD200_PRO_II);

    memcpy(previous, legacy, sizeof(legacy));
    previous[2] = GROUP_MODE_MULTI;
    previous[22] = 70;
    previous[23] = 3;
    previous[24] = 5;
    previous[25] = 2;
    previous[26] = 12;
    previous_size = 26;
    assert(settings_init() == ESP_OK);
    before = settings_get();
    assert(settings_multi_group(&before.values) == 2 && before.values.radio_id == 0);
    previous_size = sizeof(previous);
    assert(settings_init() == ESP_OK);
    before = settings_get();
    assert(settings_multi_group(&before.values) == 2 && before.values.radio_id == 12);
    assert(before.values.test_group == 2 && before.values.receivers[1] == RECEIVER_AD200_PRO_II);

    settings_t next = before.values;
    next.groups[1].mode = GROUP_MODE_MULTI;
    next.multi = (multi_setting_t){.level = 80, .count = 7, .hz = 20};
    next.test_group = 2;
    next.radio_id = 12;
    assert(settings_save(&next, before.revision) == ESP_OK);
    assert(legacy[2] == GROUP_MODE_TTL && legacy[21] == 0xff);
    assert(settings_init() == ESP_OK);
    const settings_snapshot_t revived = settings_get();
    assert(revived.persistent && revived.values.multi.level == 80 && revived.values.multi.count == 7);
    assert(revived.values.multi.hz == 20 && revived.values.test_group == 2);
    assert(revived.values.radio_id == 12);
    assert(revived.values.groups[0].level == 60 && revived.values.groups[1].mode == GROUP_MODE_MULTI);

    next.multi = (multi_setting_t){.level = 20, .count = 8, .hz = 99};
    assert(settings_save(&next, revived.revision) == ESP_ERR_INVALID_ARG);
    assert(settings_multi_max_count(20, 99) == 2 && settings_multi_max_count(90, 99) == 40);
    assert(settings_multi_max_count(20, 51) == 2 && settings_multi_max_count(10, 1) == 0);
    next = revived.values;
    next.test_group = 1;
    fail_commit = true;
    assert(settings_save(&next, revived.revision) == ESP_FAIL);
    assert(settings_get().values.test_group == 2);
    fail_commit = false;
}

static int test_iq(void *context, uint32_t sample, int i, int q)
{
    int (*peaks)[4] = context;
    if (sample >= 320 && sample <= 15681) {
        const unsigned delta = sample - 320;
        const unsigned bit = delta / 160;
        const unsigned offset = delta % 160;
        if (bit < 97 && offset < 2) {
            peaks[bit][offset * 2] = i;
            peaks[bit][offset * 2 + 1] = q;
        }
    }
    return 0;
}

static void check_lighting(void)
{
    const settings_snapshot_t before = settings_get();
    settings_t draft = before.values;
    draft.radio_id = 32;
    draft.channel = 22;
    draft.test_group = 3;
    memset(draft.groups, 0, sizeof(draft.groups));
    assert(settings_read_lighting(5, &draft) == ESP_FAIL);
    assert(settings_store_lighting(5) == ESP_OK);
    assert(settings_read_lighting(5, &draft) == ESP_OK);
    assert(draft.channel == 22 && draft.radio_id == 32 && draft.test_group == 3);
    assert(memcmp(draft.groups, before.values.groups, sizeof(draft.groups)) == 0);
    assert(memcmp(draft.receivers, before.values.receivers, sizeof(draft.receivers)) == 0);
    assert(draft.multi.hz == before.values.multi.hz);
    assert(settings_store_lighting(LIGHTING_PRESET_COUNT) == ESP_ERR_INVALID_ARG);
    assert(settings_shift_manual(&draft, 10));
    assert(draft.groups[0].level == 70 && draft.groups[1].mode == GROUP_MODE_MULTI);
    const settings_t limit = draft;
    assert(!settings_shift_manual(&draft, 10));
    assert(memcmp(&draft, &limit, sizeof(draft)) == 0);
    assert(settings_shift_manual(&draft, -10));
    assert(draft.groups[0].level == before.values.groups[0].level);

    ui_model_t panel = {.remote_panel = true, .page = PAGE_GROUP};
    assert(ui_view_touch(&panel, 34, 22).action == ACT_GROUP_NEXT);
    panel.page = PAGE_SETTINGS;
    assert(ui_view_touch(&panel, 175, 297).action == ACT_LIGHTING_OPEN);
    panel.page = PAGE_LIGHTING;
    const ui_event_t sixth = ui_view_touch(&panel, 193, 115);
    assert(sixth.action == ACT_LIGHTING_SLOT && sixth.arg == 5);
    assert(ui_view_touch(&panel, 65, 165).action == ACT_PRESET_SAVE);
    assert(ui_view_touch(&panel, 175, 165).action == ACT_PRESET_LOAD);
    assert(ui_view_touch(&panel, 65, 247).arg == -1);
    assert(ui_view_touch(&panel, 175, 247).arg == 1);
    assert(ui_view_touch(&panel, 120, 25).action == ACT_LAMP_OPEN);
    panel.page = PAGE_LAMP;
    const ui_event_t zoom = ui_view_touch(&panel, 122, 283);
    assert(zoom.action == ACT_ZOOM_SET && zoom.arg == 200);
}

static void check_frame(godox_property_t property, uint8_t address, uint8_t key, uint8_t value)
{
    int peaks[97][4] = {{0}};
    uint8_t frame[12] = {0};
    unsigned tail = 0;
    assert(godox_property_iq(property, 0, test_iq, peaks));
    for (unsigned n = 0; n < 97; ++n) {
        const int *s = peaks[n];
        tail = s[0] * s[3] - s[1] * s[2] < 0;
        if (n < 96) frame[n / 8] = (uint8_t)(frame[n / 8] << 1 | tail);
    }
    const uint8_t expected[] = {0xaa, 0xaa, 0xaa, 0xaa, 0xc3, 0x68, 0xc3, 0x68, 0xa9, address, key, value};
    assert(memcmp(frame, expected, sizeof(frame)) == 0);
    assert(tail == (value & 1));
}

static void check_short_frame(void)
{
    int peaks[97][4] = {{0}};
    assert(godox_short_iq(0x09, 1, test_iq, peaks));
    uint8_t frame[10] = {0};
    unsigned tail = 0;
    for (unsigned n = 0; n < 81; ++n) {
        const int *s = peaks[n];
        tail = s[0] * s[3] - s[1] * s[2] < 0;
        if (n < 80) frame[n / 8] = (uint8_t)(frame[n / 8] << 1 | tail);
    }
    const uint8_t expected[] = {0xaa, 0xaa, 0xaa, 0xaa, 0x61, 0xb4, 0x61, 0xb4, 0xd5, 0x09};
    assert(memcmp(frame, expected, sizeof(frame)) == 0);
    assert(tail == 1);
}

static void check_receivers(void)
{
    const settings_snapshot_t original = settings_get();
    settings_t profile = original.values;
    assert(settings_set_receiver(&profile, 5, RECEIVER_AD200_PRO));
    assert(settings_set_receiver(&profile, 6, RECEIVER_AD200_PRO_II));
    assert(settings_power_limit(&profile, 5) == 80);
    assert(!settings_can_multi(&profile, 5) && !settings_can_multi(&profile, 6));

    profile.groups[5].mode = GROUP_MODE_MULTI;
    assert(settings_save(&profile, original.revision) == ESP_ERR_INVALID_ARG);
    profile.groups[1].mode = GROUP_MODE_M;
    assert(settings_multi_group(&profile) == 6 && settings_can_multi(&profile, 6));
    godox_property_t frames[GODOX_GROUP_PROPERTY_MAX];
    assert(godox_group_properties(&profile, 6, false, frames) == 4);
    check_frame(frames[0], 0x0f, 0xb1, 2);
    check_frame(frames[1], 0x0f, 0xbd, 80);

    profile.groups[4] = (group_setting_t){GROUP_MODE_M, 80};
    assert(settings_set_receiver(&profile, 5, RECEIVER_V860_II));
    assert(profile.groups[4].mode == GROUP_MODE_OFF && profile.groups[4].level == 70);
    assert(godox_group_properties(&profile, 5, false, frames) == 2);
    check_frame(frames[1], 0x0e, 0xbc, 0xff);
    assert(settings_save(&profile, original.revision) == ESP_OK);
    assert(settings_init() == ESP_OK);
    const settings_snapshot_t revived = settings_get();
    assert(revived.values.receivers[5] == RECEIVER_AD200_PRO_II && settings_multi_group(&revived.values) == 6);
    assert(revived.values.receivers[4] == RECEIVER_V860_II && revived.values.groups[4].mode == GROUP_MODE_OFF);
}

static void check_radio(void)
{
    const settings_t profile = settings_get().values;
    godox_property_t frames[GODOX_GROUP_PROPERTY_MAX];
    assert(godox_group_properties(&profile, 2, false, frames) == 4);
    check_frame(frames[0], 0x0b, 0xb1, 2);
    check_frame(frames[1], 0x0b, 0xbd, 80);
    check_frame(frames[2], 0x50, 0xbe, 7);
    check_frame(frames[3], 0x50, 0xbf, 20);
    assert(godox_group_properties(&profile, 2, true, frames) == 2);
    check_frame(frames[1], 0x0b, 0xbd, 0xff);
    assert(godox_group_properties(&profile, 1, true, frames) == 2);
    check_frame(frames[1], 0x0a, 0xbc, 0xff);
    assert(godox_group_properties(&profile, 1, false, frames) == 2);
    check_frame(frames[1], 0x0a, 0xbc, 60);
}

static void check_ui(void)
{
    ui_model_t model = {.settings = settings_get().values, .page = PAGE_HOME};
    assert(ui_view_touch(&model, 35, 270).action == ACT_TEST_SCOPE_OPEN);
    assert(ui_view_touch(&model, 102, 270).action == ACT_TEST);
    assert(ui_view_touch(&model, 207, 22).action == ACT_SETTINGS_OPEN);
    assert(ui_view_gesture(&model, 67, 150, 20, 152).arg == 1);
    model.page = PAGE_TEST_SCOPE;
    const ui_event_t b = ui_view_touch(&model, 25, 150);
    assert(b.action == ACT_TEST_SCOPE_SET && b.arg == 2);
    assert(ui_view_touch(&model, 25, 100).arg == 0);
    assert(ui_view_touch(&model, 145, 150).action == ACT_NONE);
    model.page = PAGE_GROUP;
    model.group = 1;
    assert(ui_view_touch(&model, 123, 21).action == ACT_RECEIVER_OPEN);
    assert(ui_view_touch(&model, 200, 70).action == ACT_MULTI_OPEN);
    model.page = PAGE_RECEIVER;
    const ui_event_t receiver = ui_view_touch(&model, 119, 236);
    assert(receiver.action == ACT_RECEIVER_SET && receiver.arg == RECEIVER_AD200_PRO_II);
    model.page = PAGE_MULTI;
    const ui_event_t hz = ui_view_touch(&model, 208, 180);
    assert(hz.action == ACT_MULTI_STEP && hz.arg == 3);
    assert(ui_view_touch(&model, 125, 270).action == ACT_MULTI_SAVE);
    assert(ui_view_touch(&model, 195, 20).action == ACT_BACK);
    model.page = PAGE_SETTINGS;
    const ui_event_t idrow = ui_view_touch(&model, 120, 93);
    assert(idrow.action == ACT_ID_OPEN);
    model.page = PAGE_ID;
    assert(ui_view_touch(&model, 46, 125).action == ACT_ID_DIGIT &&
           ui_view_touch(&model, 46, 125).arg == 1);
    assert(ui_view_touch(&model, 198, 201).arg == 9);
    assert(ui_view_touch(&model, 46, 239).action == ACT_ID_OFF);
    assert(ui_view_touch(&model, 198, 239).action == ACT_ID_BACKSPACE);
    assert(ui_view_touch(&model, 120, 276).action == ACT_ID_CONFIRM);
}

int main(void)
{
    check_profile();
    check_radio();
    check_short_frame();
    check_ui();
    check_lighting();
    check_receivers();
    check_frame((godox_property_t){2, 0xb2, 105}, 0x0b, 0xb2, 105);
    check_frame((godox_property_t){2, 0xd3, 1}, 0x0b, 0xd3, 1);
    check_frame((godox_property_t){2, 0xd1, 50}, 0x0b, 0xd1, 50);
    puts("Profile migration, RF frames, touchscreen controls and lighting presets passed");
}
