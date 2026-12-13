#pragma once

#include <stdbool.h>

#include "esp_err.h"

/* Camera hot-shoe sync input on the multifunction header, GPIO18.
 * The opto-coupler output is active low: closed camera sync contact = low. */
esp_err_t hotshoe_start(void);
void hotshoe_set_enabled(bool enabled);
bool hotshoe_get_enabled(void);
int hotshoe_level(void);
void hotshoe_simulate(void);
