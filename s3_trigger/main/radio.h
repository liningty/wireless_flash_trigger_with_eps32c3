#pragma once

#include "ui_view.h"

typedef enum {
    RADIO_NO_EVENT,
    RADIO_ACCEPTED,
    RADIO_REJECTED,
    RADIO_TIMEOUT,
    RADIO_QUEUED_FIRE,
    RADIO_PRESET_EMPTY,
    RADIO_RATIO_LIMIT,
    RADIO_LIGHTING_NOT_SENT,
    RADIO_PRESET_SAVED,
    RADIO_LIGHTING_QUEUED,
} radio_feedback_t;

void radio_init(void);
void radio_poll(ui_model_t *panel);
bool radio_send(const char *command);
void radio_refresh(void);
radio_feedback_t radio_feedback(void);
