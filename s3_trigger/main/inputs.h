#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int turn;
    bool press;
    bool hold;
    bool test;
} input_event_t;

void inputs_init(void);
input_event_t inputs_poll(int64_t now);
int inputs_supply_mv(void);
