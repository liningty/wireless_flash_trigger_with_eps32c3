#include "trigger.h"
#include "speaker.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"

#define SYNC_PIN   GPIO_NUM_18
#define ARM_US     INT64_C(60000000)
#define PULSE_US   INT64_C(25000)
#define RECYCLE_US INT64_C(3500000)
#define TICK_US    INT64_C(5000)

static const char *const phase_names[] = {
    "locked", "ready", "countdown", "pulse", "cooldown", "fault"
};

static SemaphoreHandle_t mutex;
static trigger_phase_t phase = TRIGGER_LOCKED;
static int64_t arm_until;
static int64_t phase_until;
static int64_t cooldown_until;
static uint32_t pulses;
static esp_timer_handle_t tick_timer;

static bool output_set(bool high)
{
#ifndef CONFIG_YINSHANQI_DRY_RUN
    if (gpio_set_level(SYNC_PIN, high) != ESP_OK) {
        gpio_set_level(SYNC_PIN, 0);
        phase = TRIGGER_FAULT;
        arm_until = 0;
        return false;
    }
#else
    (void)high;
#endif
    return true;
}

static void begin_pulse(int64_t now)
{
    if (output_set(true)) {
        phase = TRIGGER_PULSE;
        phase_until = now + PULSE_US;
        cooldown_until = now + RECYCLE_US;
        ++pulses;
        speaker_notify_shot();
    }
}

static void advance(int64_t now)
{
    if (phase == TRIGGER_PULSE) {
        if (now >= phase_until && output_set(false)) {
            phase = TRIGGER_COOLDOWN;
        }
        return;
    }
    if (phase == TRIGGER_FAULT) {
        return;
    }
    if (now >= arm_until) {
        phase = TRIGGER_LOCKED;
    } else if (phase == TRIGGER_COUNTDOWN && now >= phase_until) {
        begin_pulse(now);
    } else if (phase == TRIGGER_COOLDOWN && now >= cooldown_until) {
        phase = TRIGGER_READY;
    }
}

static void tick(void *arg)
{
    (void)arg;
    xSemaphoreTake(mutex, portMAX_DELAY);
    advance(esp_timer_get_time());
    xSemaphoreGive(mutex);
}

esp_err_t trigger_init(void)
{
#ifndef CONFIG_YINSHANQI_DRY_RUN
    esp_err_t err = gpio_set_level(SYNC_PIN, 0);
    if (err != ESP_OK) {
        return err;
    }
    const gpio_config_t config = {
        .pin_bit_mask = UINT64_C(1) << SYNC_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    err = gpio_config(&config);
    if (err != ESP_OK) {
        return err;
    }
#endif
    mutex = xSemaphoreCreateMutex();
    if (!mutex) {
        return ESP_ERR_NO_MEM;
    }
    const esp_timer_create_args_t timer = {
        .callback = tick,
        .name = "sync output",
    };
    esp_err_t timer_err = esp_timer_create(&timer, &tick_timer);
    if (timer_err != ESP_OK) {
        return timer_err;
    }
    return esp_timer_start_periodic(tick_timer, TICK_US);
}

bool trigger_arm(void)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    const int64_t now = esp_timer_get_time();
    advance(now);
    const bool allowed = phase == TRIGGER_LOCKED;
    if (allowed) {
        arm_until = now + ARM_US;
        phase = now < cooldown_until ? TRIGGER_COOLDOWN : TRIGGER_READY;
    }
    xSemaphoreGive(mutex);
    return allowed;
}

void trigger_disarm(void)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    arm_until = 0;
    const bool faulted = phase == TRIGGER_FAULT;
    if (output_set(false) && !faulted) {
        phase = TRIGGER_LOCKED;
    }
    xSemaphoreGive(mutex);
}

bool trigger_fire(uint32_t delay_ms)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    const int64_t now = esp_timer_get_time();
    const int64_t delay_us = delay_ms * INT64_C(1000);
    advance(now);
    bool accepted = delay_ms <= 5000 && phase == TRIGGER_READY &&
                    now + delay_us < arm_until;
    if (accepted && delay_ms) {
        phase = TRIGGER_COUNTDOWN;
        phase_until = now + delay_us;
    } else if (accepted) {
        begin_pulse(now);
        accepted = phase == TRIGGER_PULSE;
    }
    xSemaphoreGive(mutex);
    return accepted;
}

trigger_status_t trigger_status(void)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    const int64_t now = esp_timer_get_time();
    advance(now);
    int64_t until = now;
    switch (phase) {
    case TRIGGER_READY: until = arm_until; break;
    case TRIGGER_COUNTDOWN:
    case TRIGGER_PULSE: until = phase_until; break;
    case TRIGGER_COOLDOWN: until = cooldown_until; break;
    default: break;
    }
    const trigger_status_t status = {
        .phase = phase,
        .remaining_ms = until > now ? (uint32_t)((until - now + 999) / 1000) : 0,
        .pulses = pulses,
#ifdef CONFIG_YINSHANQI_DRY_RUN
        .dry_run = true,
#endif
#ifdef CONFIG_YINSHANQI_WIRED_LIGHTS
        .wired = true,
#endif
    };
    xSemaphoreGive(mutex);
    return status;
}

const char *trigger_phase_name(trigger_phase_t value)
{
    return phase_names[value];
}
