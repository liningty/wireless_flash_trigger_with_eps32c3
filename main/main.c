#include "esp_log.h"
#include "interfaces.h"
#include "trigger.h"
#include "settings.h"
#include "speaker.h"

void app_main(void)
{
    ESP_ERROR_CHECK(trigger_init());

    esp_err_t settings_err = settings_init();
    if (settings_err == ESP_ERR_NO_MEM) {
        ESP_ERROR_CHECK(settings_err);
    } else if (settings_err != ESP_OK) {
        ESP_LOGW("yinshanqi", "Settings stored in RAM only: %s", esp_err_to_name(settings_err));
    }

    static panel_network_t network;
    esp_err_t result = web_ui_start(&network);
    if (result != ESP_OK) {
        network = (panel_network_t){0};
        ESP_LOGE("yinshanqi", "Wi-Fi panel: %s", esp_err_to_name(result));
    }

    result = board_ui_start(&network);
    if (result != ESP_OK) {
        ESP_LOGE("yinshanqi", "On-board panel: %s", esp_err_to_name(result));
    }

    result = speaker_start();
    if (result != ESP_OK) {
        ESP_LOGW("yinshanqi", "On-board speaker: %s", esp_err_to_name(result));
    }
}
