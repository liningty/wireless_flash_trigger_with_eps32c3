#pragma once

#include "esp_err.h"

typedef struct {
    char ssid[20];
    char password[13];
} panel_network_t;

esp_err_t web_ui_start(panel_network_t *network);
esp_err_t board_ui_start(const panel_network_t *network);
