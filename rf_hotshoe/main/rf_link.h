#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
    RF_SRC_UI,
    RF_SRC_HOTSHOE,
    RF_SRC_CONSOLE,
    RF_SRC_BURST,
} rf_source_t;

typedef struct {
    bool ready;
    bool failed;
    bool firing;
    bool burst_running;
    uint32_t fires;
    uint32_t hotshoe_fires;
    uint32_t dropped;
    uint32_t last_latency_us;
    uint32_t last_hotshoe_latency_us;
    uint32_t console_tests;
    uint8_t console_test_group;
    bool console_test_ok;
    int64_t last_fire_us;
    int64_t last_power_us;
    bool last_power_ok;
    uint8_t last_power_group;
    uint8_t last_power_att;
    char error[48];
} rf_status_t;

esp_err_t rf_link_start(void);

bool rf_link_fire(rf_source_t source);
bool rf_link_test(rf_source_t source, uint8_t group);
void rf_link_fire_hotshoe(int64_t edge_us);
void rf_link_apply_group(uint8_t group);
void rf_link_apply_all(void);
bool rf_link_apply_groups(uint8_t group_mask);
bool rf_link_set_modifier(uint8_t group, uint8_t key, uint8_t value);
void rf_link_set_id(uint8_t radio_id);
void rf_link_set_channel(uint8_t channel);
bool rf_link_start_burst(void);
void rf_link_stop_burst(void);

rf_status_t rf_link_status(void);
