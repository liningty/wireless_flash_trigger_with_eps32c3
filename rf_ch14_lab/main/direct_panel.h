#pragma once

#include <stdbool.h>

#include "esp_err.h"

typedef struct {
    bool (*power)(char group, unsigned stop);
    bool (*fire)(void);
} direct_panel_actions_t;

esp_err_t direct_panel_start(const direct_panel_actions_t *actions);
