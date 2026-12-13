#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "direct_panel.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "espsdrtx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "godox_property.h"
#include "hardware/port.h"

enum {
    CH14_KHZ = 2434500,
    IQ_SAMPLES = GODOX_IQ_SAMPLES,
    ON_US = 399,
    COPY_GAP_US = 2000,
    PHASE_GAP_MS = 20,
};

// Buffer order must match tools/make_test_iq.py.
enum frame { PREPARE, TEST, UNPREPARE, FRAME_COUNT };

extern const uint8_t iq_start[] asm("_binary_ch14_sequence_iq_bin_start");
extern const uint8_t iq_end[] asm("_binary_ch14_sequence_iq_bin_end");

static portMUX_TYPE radio_lock = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t command_lock;

static int64_t IRAM_ATTR gate_frame(void)
{
    portENTER_CRITICAL(&radio_lock);
    const int64_t start = esp_timer_get_time();
    hw_loop_run(IQ_SAMPLES, ESPSDRTX_40MSPS);
    // Stop the DAC within its 408 us loop so a buffer cannot repeat.
    esp_rom_delay_us(ON_US);
    hw_release();
    const int64_t elapsed = esp_timer_get_time() - start;
    portEXIT_CRITICAL(&radio_lock);
    return elapsed;
}

static int64_t emit_frame(void)
{
    hw_tx_take();
    const int64_t elapsed = gate_frame();
    hw_tx_off();
    hw_to_rx();
    return elapsed;
}

static esp_err_t setup_radio(void)
{
    static bool ready = false;
    if (ready) {
        return ESP_OK;
    }
    if ((size_t)(iq_end - iq_start) != FRAME_COUNT * IQ_SAMPLES * 2 * sizeof(int16_t) ||
        IQ_SAMPLES > ESPSDRTX_MAX_SAMPLES || ((uintptr_t)iq_start & 1)) {
        return ESP_ERR_INVALID_SIZE;
    }
    const esp_err_t err = espsdrtx_begin(CH14_KHZ);
    ready = err == ESP_OK;
    return err;
}

static void send_copies(unsigned count, int64_t *gates)
{
    for (unsigned copy = 0; copy < count; ++copy) {
        if (copy) {
            esp_rom_delay_us(COPY_GAP_US);
        }
        gates[copy] = emit_frame();
    }
}

static esp_err_t send_phase(enum frame frame, unsigned count, int64_t *gates)
{
    const int16_t *samples = (const int16_t *)iq_start + frame * IQ_SAMPLES * 2;
    const esp_err_t err = espsdrtx_load(samples, IQ_SAMPLES);
    if (err != ESP_OK) {
        return err;
    }
    send_copies(count, gates);
    return ESP_OK;
}

static bool valid_gates(const int64_t *gates, unsigned count, int minimum)
{
    for (unsigned i = 0; i < count; ++i) {
        if (gates[i] < minimum || gates[i] >= 408) return false;
    }
    return true;
}

static bool send_test(void)
{
    const unsigned copies[] = {1, 2, 2};
    const char *const names[] = {"PREPARE", "TEST", "UNPREPARE"};
    int64_t gates[5];
    unsigned offset = 0;
    for (enum frame frame = PREPARE; frame < FRAME_COUNT; ++frame) {
        const esp_err_t err = send_phase(frame, copies[frame], gates + offset);
        if (err != ESP_OK) {
            printf("TX SEQUENCE FAILED at %s: %s\n", names[frame], esp_err_to_name(err));
            return false;
        }
        offset += copies[frame];
        if (frame != UNPREPARE) {
            vTaskDelay(pdMS_TO_TICKS(PHASE_GAP_MS) + 1);
        }
    }
    printf("TX COMPLETE CH14 ID=OFF: one logical TEST; gates=%lld/%lld/%lld/%lld/%lld us\n",
           (long long)gates[0], (long long)gates[1], (long long)gates[2],
           (long long)gates[3], (long long)gates[4]);
    return valid_gates(gates, 5, 393);
}

static bool send_power(char group, const char *label, uint8_t value)
{
    int64_t prepare_gate;
    if (send_phase(PREPARE, 1, &prepare_gate) != ESP_OK || !valid_gates(&prepare_gate, 1, 393)) {
        puts("POWER TX FAILED sending prepare");
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(PHASE_GAP_MS) + 1);
    int64_t mode_gates[2], power_gates[2];
    if (!godox_property_iq(group, 0xb1, 1, espsdrtx_put, NULL)) {
        puts("POWER TX FAILED loading manual mode");
        return false;
    }
    send_copies(2, mode_gates);
    vTaskDelay(pdMS_TO_TICKS(PHASE_GAP_MS) + 1);
    if (!godox_property_iq(group, 0xbc, value, espsdrtx_put, NULL)) {
        puts("POWER TX FAILED loading power");
        return false;
    }
    send_copies(2, power_gates);
    printf("POWER TX COMPLETE CH14 ID=OFF group=%c power=%s value=0x%02X; gates=%lld/%lld/%lld/%lld us\n",
           group, label, (unsigned)value, (long long)mode_gates[0], (long long)mode_gates[1],
           (long long)power_gates[0], (long long)power_gates[1]);
    return valid_gates(mode_gates, 2, 397) && valid_gates(power_gates, 2, 397);
}

static bool begin_command(void)
{
    if (!command_lock || xSemaphoreTake(command_lock, pdMS_TO_TICKS(250)) != pdTRUE) {
        puts("TX PREP FAILED: radio busy");
        return false;
    }
    const esp_err_t err = setup_radio();
    if (err == ESP_OK) return true;
    printf("TX PREP FAILED: %s\n", esp_err_to_name(err));
    xSemaphoreGive(command_lock);
    return false;
}

static bool run_power(char group, const char *label, uint8_t value)
{
    if (!begin_command()) return false;
    const bool sent = send_power(group, label, value);
    xSemaphoreGive(command_lock);
    return sent;
}

static bool run_fire(void)
{
    static int64_t recycle_until;
    if (!begin_command()) return false;
    bool sent = false;
    if (esp_timer_get_time() >= recycle_until) {
        sent = send_test();
        recycle_until = esp_timer_get_time() + 3500000;
    } else {
        puts("TX PREP FAILED: recycle delay active");
    }
    xSemaphoreGive(command_lock);
    return sent;
}

static bool panel_power(char group, unsigned stop)
{
    if (stop > 9) return false;
    char label[14];
    snprintf(label, sizeof(label), "1/%u", 1u << stop);
    return run_power(group, label, stop * 10);
}

static bool command_line(char *line, size_t capacity)
{
    size_t length = 0;
    bool overflow = false;
    for (;;) {
        int character = getchar();
        if (character == EOF) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(10));
        } else if (character == '\r' || character == '\n') {
            if (length || overflow) {
                line[length] = 0;
                return !overflow;
            }
        } else if (character != '\0' && length + 1 < capacity) {
            line[length++] = (char)character;
        } else {
            overflow = true;
        }
    }
}

void app_main(void)
{
    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);
    command_lock = xSemaphoreCreateMutex();
    static const direct_panel_actions_t panel_actions = {.power = panel_power, .fire = run_fire};
    const esp_err_t panel = direct_panel_start(&panel_actions);
    if (panel != ESP_OK) printf("Panel unavailable: %s\n", esp_err_to_name(panel));
    printf("READY CH14 ID=OFF carrier=%u kHz; UART commands: POWER and FIRE CH14\n", CH14_KHZ);

    bool spent = false;
    for (;;) {
        char line[24];
        if (!command_line(line, sizeof(line))) {
            puts("Invalid command");
            continue;
        }
        const bool fire = strcmp(line, "FIRE CH14") == 0;
        uint8_t power = 0;
        if (!fire && (strncmp(line, "POWER ", 6) || line[6] < 'A' || line[6] > 'E' ||
                      line[7] != ' ' || !godox_power_value(line + 8, &power))) {
            puts("Use POWER A 1/128 or FIRE CH14");
            continue;
        }
        if (fire && spent) {
            printf("One test attempt has already run this boot.\n");
            continue;
        }
        if (fire) {
            spent = true;
            run_fire();
        } else {
            run_power(line[6], line + 8, power);
        }
    }
}
