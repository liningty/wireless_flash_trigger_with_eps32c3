#include "hotshoe.h"

#include <stdint.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "rf_link.h"
#include "settings.h"

#define TAG "hotshoe"

enum {
    HOTSHOE_GPIO = 18,
    REFRACTORY_US = 20000,
};

static SemaphoreHandle_t edge_sem;
static volatile int64_t last_edge_us;
static volatile bool enabled;

static void IRAM_ATTR on_edge(void *arg)
{
    (void)arg;
    const int64_t now = esp_timer_get_time();
    if (now - last_edge_us < REFRACTORY_US) {
        return;
    }
    last_edge_us = now;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(edge_sem, &woken);
    if (woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

static void hotshoe_task(void *arg)
{
    (void)arg;
    for (;;) {
        if (xSemaphoreTake(edge_sem, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (!enabled) {
            continue;
        }
        const int64_t edge = last_edge_us;
        ESP_LOGI(TAG, "camera sync edge, queueing fire");
        rf_link_fire_hotshoe(edge);
    }
}

esp_err_t hotshoe_start(void)
{
    edge_sem = xSemaphoreCreateBinary();
    if (!edge_sem) {
        return ESP_ERR_NO_MEM;
    }

    /* GPIO18 is the native USB D- pin on the C3, but this board downloads and
     * logs over the CH343P UART, so the pin is free on the multifunction
     * header. Keep the internal pull-up: the opto transistor only pulls low. */
    gpio_reset_pin(HOTSHOE_GPIO);
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << HOTSHOE_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        return err;
    }

    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    err = gpio_isr_handler_add(HOTSHOE_GPIO, on_edge, NULL);
    if (err != ESP_OK) {
        return err;
    }

    const settings_snapshot_t snapshot = settings_get();
    enabled = snapshot.values.hotshoe != 0;
    if (!enabled) {
        gpio_intr_disable(HOTSHOE_GPIO);
    }

    if (xTaskCreate(hotshoe_task, "hotshoe", 3072, NULL, 6, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "GPIO%u input ready (pull-up, falling edge), %s",
             (unsigned)HOTSHOE_GPIO, enabled ? "enabled" : "disabled");
    return ESP_OK;
}

void hotshoe_set_enabled(bool on)
{
    enabled = on;
    if (on) {
        gpio_intr_enable(HOTSHOE_GPIO);
    } else {
        gpio_intr_disable(HOTSHOE_GPIO);
    }
}

bool hotshoe_get_enabled(void)
{
    return enabled;
}

int hotshoe_level(void)
{
    return gpio_get_level(HOTSHOE_GPIO);
}

void hotshoe_simulate(void)
{
    last_edge_us = esp_timer_get_time();
    if (edge_sem) {
        xSemaphoreGive(edge_sem);
    }
}
