#include <stdint.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#define TAG "flash_bridge"
#define DEVICE_NAME "Yinshanqi BLE"

enum {
    TRIGGER_PIN = GPIO_NUM_40,
    PULSE_US = 5000,
    COOLDOWN_US = 300000,
};

/* 0f0839b4-6c9a-41c8-a880-5999f22c71d0 and ...71d1, in BLE byte order. */
static const ble_uuid128_t service_uuid =
    BLE_UUID128_INIT(0xd0, 0x71, 0x2c, 0xf2, 0x99, 0x59, 0x80, 0xa8,
                    0xc8, 0x41, 0x9a, 0x6c, 0xb4, 0x39, 0x08, 0x0f);
static const ble_uuid128_t trigger_uuid =
    BLE_UUID128_INIT(0xd1, 0x71, 0x2c, 0xf2, 0x99, 0x59, 0x80, 0xa8,
                    0xc8, 0x41, 0x9a, 0x6c, 0xb4, 0x39, 0x08, 0x0f);

static esp_timer_handle_t pulse_timer;
static int64_t last_pulse_us;
static uint8_t own_address_type;

/* ESP-IDF's NimBLE store initializer is used by the bundled bleprph example. */
void ble_store_config_init(void);

static void release_pin(void *arg)
{
    (void)arg;
    gpio_set_level(TRIGGER_PIN, 1);
}

/* The GATT callback runs on the NimBLE host task. The timer only releases the pin. */
static int trigger_access(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr_handle;
    (void)arg;
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        const char *state = gpio_get_level(TRIGGER_PIN) ? "READY" : "LINE_LOW";
        return os_mbuf_append(ctxt->om, state, strlen(state)) == 0 ?
               0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    char command[4];
    if (OS_MBUF_PKTLEN(ctxt->om) != sizeof(command) ||
        os_mbuf_copydata(ctxt->om, 0, sizeof(command), command) != 0 ||
        memcmp(command, "FIRE", sizeof(command)) != 0) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    const int64_t now = esp_timer_get_time();
    if (!gpio_get_level(TRIGGER_PIN) || esp_timer_is_active(pulse_timer) ||
        (last_pulse_us && now - last_pulse_us < COOLDOWN_US)) {
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    gpio_set_level(TRIGGER_PIN, 0);
    const esp_err_t err = esp_timer_start_once(pulse_timer, PULSE_US);
    if (err != ESP_OK) {
        release_pin(NULL);
        ESP_LOGE(TAG, "pulse timer: %s", esp_err_to_name(err));
        return BLE_ATT_ERR_UNLIKELY;
    }
    last_pulse_us = now;
    ESP_LOGI(TAG, "BLE FIRE conn=%u GPIO%u low %u us", conn_handle, TRIGGER_PIN, PULSE_US);
    return 0;
}

static const struct ble_gatt_chr_def characteristics[] = {
    {
        .uuid = &trigger_uuid.u,
        .access_cb = trigger_access,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC,
    },
    {0},
};

static const struct ble_gatt_svc_def services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &service_uuid.u,
        .characteristics = characteristics,
    },
    {0},
};

static void advertise(void);

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status) {
            advertise();
        } else {
            ESP_LOGI(TAG, "connected, handle=%u", event->connect.conn_handle);
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        ESP_LOGI(TAG, "encryption status=%d", event->enc_change.status);
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        struct ble_gap_conn_desc connection;
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &connection) != 0) {
            return BLE_GAP_REPEAT_PAIRING_IGNORE;
        }
        ble_store_util_delete_peer(&connection.peer_id_addr);
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    default:
        break;
    }
    return 0;
}

static void advertise(void)
{
    const struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = &service_uuid,
        .num_uuids128 = 1,
        .uuids128_is_complete = 1,
    };
    const struct ble_hs_adv_fields scan_response = {
        .name = (const uint8_t *)DEVICE_NAME,
        .name_len = sizeof(DEVICE_NAME) - 1,
        .name_is_complete = 1,
    };
    const struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN,
    };
    int rc = ble_gap_adv_set_fields(&fields);
    if (!rc) rc = ble_gap_adv_rsp_set_fields(&scan_response);
    if (!rc) rc = ble_gap_adv_start(own_address_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    if (rc) {
        ESP_LOGE(TAG, "advertising failed: %d", rc);
    } else {
        ESP_LOGI(TAG, "advertising %s", DEVICE_NAME);
    }
}

static void host_sync(void)
{
    int rc = ble_hs_util_ensure_addr(0);
    if (!rc) rc = ble_hs_id_infer_auto(0, &own_address_type);
    if (rc) {
        ESP_LOGE(TAG, "BLE address: %d", rc);
        return;
    }
    advertise();
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    /* Preload the released level before enabling the open-drain output. */
    ESP_ERROR_CHECK(gpio_set_level(TRIGGER_PIN, 1));
    const gpio_config_t output = {
        .pin_bit_mask = 1ULL << TRIGGER_PIN,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
    };
    ESP_ERROR_CHECK(gpio_config(&output));
    const esp_timer_create_args_t timer = {.callback = release_pin, .name = "flash-pulse"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &pulse_timer));

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nimble_port_init());
    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_svc_gap_device_name_set(DEVICE_NAME) ||
        ble_gatts_count_cfg(services) || ble_gatts_add_svcs(services)) {
        ESP_LOGE(TAG, "could not register the flash service");
        return;
    }
    ble_hs_cfg.sync_cb = host_sync;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_store_config_init();
    ESP_LOGI(TAG, "GPIO%u open-drain, idle=%d", TRIGGER_PIN, gpio_get_level(TRIGGER_PIN));
    nimble_port_freertos_init(host_task);
}
