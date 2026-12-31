#include "esp_log.h"
#include "board_ui.h"
#include "console.h"
#include "hotshoe.h"
#include "rf_link.h"
#include "sdkconfig.h"
#include "settings.h"
#include "speaker.h"

void app_main(void)
{
    ESP_LOGI("app", "rf_hotshoe v1.0: CH14 direct RF, AD200ProII=B, V860II=A");

    esp_err_t err = settings_init();
    if (err != ESP_OK) {
        ESP_LOGW("app", "settings run from RAM: %s", esp_err_to_name(err));
    }

#ifndef CONFIG_RF_HOTSHOE_MODULE
    err = board_ui_start();
    if (err != ESP_OK) {
        ESP_LOGE("app", "on-board panel: %s", esp_err_to_name(err));
    }

    err = speaker_start();
    if (err != ESP_OK) {
        ESP_LOGW("app", "on-board speaker: %s", esp_err_to_name(err));
    }
#endif

    err = rf_link_start();
    if (err != ESP_OK) {
        ESP_LOGE("app", "radio link: %s", esp_err_to_name(err));
    }

#ifndef CONFIG_RF_HOTSHOE_MODULE
    err = hotshoe_start();
    if (err != ESP_OK) {
        ESP_LOGE("app", "hot-shoe input: %s", esp_err_to_name(err));
    }
#endif

    console_start();
}
