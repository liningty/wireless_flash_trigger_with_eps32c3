#include "interfaces.h"
#include "settings.h"
#include "trigger.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_event.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"

extern const char page_html[] asm("_binary_panel_html_start");

static char request_token[25];

static esp_err_t page(httpd_req_t *request)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, page_html);
}

static esp_err_t state_reply(httpd_req_t *request)
{
    const trigger_status_t state = trigger_status();
    const settings_snapshot_t settings = settings_get();
    const flash_settings_t v = settings.values;
    char json[350];
    snprintf(json, sizeof(json),
             "{\"state\":\"%s\",\"remainingMs\":%lu,\"pulses\":%lu,\"dryRun\":%s,\"wired\":%s,\"token\":\"%s\","
             "\"settings\":{\"channel\":%u,\"radio_id\":%u,\"power_a\":%u,\"power_b\":%u,"
             "\"confirmed\":%u,\"delay\":%u,\"revision\":%lu,\"persistent\":%s}}",
             trigger_phase_name(state.phase), (unsigned long)state.remaining_ms,
             (unsigned long)state.pulses, state.dry_run ? "true" : "false",
             state.wired ? "true" : "false", request_token,
             (unsigned)v.channel, (unsigned)v.radio_id, (unsigned)v.power_a, (unsigned)v.power_b,
             (unsigned)v.confirmed, (unsigned)v.delay, (unsigned long)settings.revision,
             settings.persistent ? "true" : "false");
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, json);
}

static bool has_token(httpd_req_t *request)
{
    char token[sizeof(request_token)];
    return httpd_req_get_hdr_value_str(request, "X-Sync-Token", token, sizeof(token)) == ESP_OK &&
           strcmp(token, request_token) == 0;
}

static esp_err_t forbidden(httpd_req_t *request)
{
        httpd_resp_set_status(request, "403 Forbidden");
        return httpd_resp_sendstr(request, "Invalid control token");
}

static esp_err_t action(httpd_req_t *request)
{
    if (!has_token(request)) {
        return forbidden(request);
    }

    if (request->content_len != 0) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Unexpected request body");
    }

    const char *command = request->user_ctx;
    bool accepted = true;
    if (strcmp(command, "arm") == 0) {
        accepted = trigger_arm();
    } else if (strcmp(command, "disarm") == 0) {
        trigger_disarm();
    } else {
        char query[24], delay[8];
        if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
            httpd_query_key_value(query, "delay", delay, sizeof(delay)) != ESP_OK ||
            strlen(delay) != 1 || !strchr("0135", delay[0])) {
            return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Use delay=0, 1, 3 or 5");
        }
        accepted = trigger_fire((uint32_t)(delay[0] - '0') * 1000);
    }
    if (!accepted) {
        httpd_resp_set_status(request, "409 Conflict");
    }
    return state_reply(request);
}

static bool integer_field(const cJSON *json, const char *key, uint32_t max, uint32_t *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, key);
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= 0 && item->valuedouble <= max)) {
        return false;
    }
    *value = (uint32_t)item->valuedouble;
    return item->valuedouble == *value;
}

static esp_err_t save_settings(httpd_req_t *request)
{
    if (!has_token(request)) {
        return forbidden(request);
    }
    char body[256];
    if (!request->content_len || request->content_len >= sizeof(body)) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid settings size");
    }
    size_t size = 0;
    while (size < request->content_len) {
        const int received = httpd_req_recv(request, body + size, request->content_len - size);
        if (received <= 0) {
            return ESP_FAIL;
        }
        size += received;
    }
    body[size] = 0;
    cJSON *json = cJSON_ParseWithOpts(body, NULL, true);
    uint32_t channel, radio_id, power_a, power_b, confirmed, delay, revision;
    const bool parsed = cJSON_IsObject(json) &&
        integer_field(json, "channel", 32, &channel) &&
        integer_field(json, "radio_id", 99, &radio_id) &&
        integer_field(json, "power_a", AD200_POWER_LIMIT, &power_a) &&
        integer_field(json, "power_b", V860_POWER_LIMIT, &power_b) &&
        integer_field(json, "confirmed", 3, &confirmed) &&
        integer_field(json, "delay", 5, &delay) &&
        integer_field(json, "revision", UINT32_MAX, &revision);
    cJSON_Delete(json);
    if (!parsed) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid settings values");
    }
    const flash_settings_t values = {channel, radio_id, power_a, power_b, confirmed, delay};
    const esp_err_t err = settings_save(values, revision);
    if (err == ESP_ERR_INVALID_STATE) {
        httpd_resp_set_status(request, "409 Conflict");
    } else if (err == ESP_ERR_INVALID_ARG) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Unsupported settings values");
    } else if (err != ESP_OK) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not save settings");
    }
    return state_reply(request);
}

static esp_err_t start_http(void)
{
    httpd_handle_t server;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    const httpd_uri_t routes[] = {
        { .uri = "/", .method = HTTP_GET, .handler = page },
        { .uri = "/api/status", .method = HTTP_GET, .handler = state_reply },
        { .uri = "/api/arm", .method = HTTP_POST, .handler = action, .user_ctx = "arm" },
        { .uri = "/api/disarm", .method = HTTP_POST, .handler = action, .user_ctx = "disarm" },
        { .uri = "/api/fire", .method = HTTP_POST, .handler = action, .user_ctx = "fire" },
        { .uri = "/api/settings", .method = HTTP_POST, .handler = save_settings },
    };
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
        return err;
    }
    for (size_t index = 0; index < sizeof(routes) / sizeof(routes[0]); ++index) {
        err = httpd_register_uri_handler(server, &routes[index]);
        if (err != ESP_OK) {
            httpd_stop(server);
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t web_ui_start(panel_network_t *network)
{
    ESP_RETURN_ON_ERROR(esp_netif_init(), "web", "init network");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), "web", "init events");
    if (!esp_netif_create_default_wifi_ap()) {
        return ESP_ERR_NO_MEM;
    }
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    config.nvs_enable = 0;
    ESP_RETURN_ON_ERROR(esp_wifi_init(&config), "web", "init Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), "web", "use RAM settings");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), "web", "set AP mode");

    snprintf(network->ssid, sizeof(network->ssid), "YINSHANQI-%04X", (unsigned)(esp_random() & 0xffff));
    snprintf(network->password, sizeof(network->password), "YS%08lX", (unsigned long)esp_random());
    wifi_config_t access_point = {
        .ap = {
            .channel = 6,
            .max_connection = 2,
            .authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    memcpy(access_point.ap.ssid, network->ssid, strlen(network->ssid));
    access_point.ap.ssid_len = strlen(network->ssid);
    memcpy(access_point.ap.password, network->password, strlen(network->password));
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &access_point), "web", "set AP config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), "web", "start AP");

    uint8_t entropy[12];
    esp_fill_random(entropy, sizeof(entropy));
    for (size_t index = 0; index < sizeof(entropy); ++index) {
        snprintf(request_token + index * 2, 3, "%02x", (unsigned)entropy[index]);
    }
    esp_err_t err = start_http();
    if (err == ESP_OK) {
        ESP_LOGI("web", "SSID %s, Wi-Fi key %s, http://192.168.4.1/",
                 network->ssid, network->password);
    }
    return err;
}
