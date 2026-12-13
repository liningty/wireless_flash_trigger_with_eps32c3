#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum {
    TRIGGER_LOCKED,
    TRIGGER_READY,
    TRIGGER_COUNTDOWN,
    TRIGGER_PULSE,
    TRIGGER_COOLDOWN,
    TRIGGER_FAULT,
} trigger_phase_t;

typedef struct {
    trigger_phase_t phase;
    uint32_t remaining_ms;
    uint32_t pulses;
    bool dry_run;
    bool wired;
} trigger_status_t;

esp_err_t trigger_init(void);
bool trigger_arm(void);
void trigger_disarm(void);
bool trigger_fire(uint32_t delay_ms);
trigger_status_t trigger_status(void);
const char *trigger_phase_name(trigger_phase_t phase);
