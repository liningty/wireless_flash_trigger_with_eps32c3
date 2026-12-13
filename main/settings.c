#include "settings.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char key[] = "profile1";
static SemaphoreHandle_t lock;
static nvs_handle_t storage;
static settings_snapshot_t current = {
    .values = { .channel = 1, .power_a = 5, .power_b = 5 },
    .revision = 1,
};

static bool valid(flash_settings_t values)
{
    return values.channel >= 1 && values.channel <= 32 && values.radio_id <= 99 &&
           values.power_a <= AD200_POWER_LIMIT && values.power_b <= V860_POWER_LIMIT &&
           values.confirmed <= 3 &&
           (values.delay == 0 || values.delay == 1 || values.delay == 3 || values.delay == 5);
}

esp_err_t settings_init(void)
{
    lock = xSemaphoreCreateMutex();
    if (!lock) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_open("sync_settings", NVS_READWRITE, &storage);
    if (err != ESP_OK) {
        return err;
    }
    current.persistent = true;
    flash_settings_t loaded;
    size_t length = sizeof(loaded);
    if (nvs_get_blob(storage, key, &loaded, &length) == ESP_OK &&
        length == sizeof(loaded) && valid(loaded)) {
        current.values = loaded;
    }
    return ESP_OK;
}

settings_snapshot_t settings_get(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    settings_snapshot_t snapshot = current;
    xSemaphoreGive(lock);
    return snapshot;
}

esp_err_t settings_save(flash_settings_t values, uint32_t revision)
{
    if (!valid(values)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    esp_err_t err = ESP_OK;
    if (revision != current.revision) {
        err = ESP_ERR_INVALID_STATE;
    } else {
        if (values.channel != current.values.channel || values.radio_id != current.values.radio_id) {
            values.confirmed = 0;
        }
        if (memcmp(&values, &current.values, sizeof(values)) != 0) {
            if (current.persistent) {
                err = nvs_set_blob(storage, key, &values, sizeof(values));
                if (err == ESP_OK) {
                    err = nvs_commit(storage);
                }
            }
            if (err == ESP_OK) {
                current.values = values;
                ++current.revision;
            }
        }
    }
    xSemaphoreGive(lock);
    return err;
}
