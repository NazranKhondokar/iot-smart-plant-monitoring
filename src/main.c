#include "plant_config.h"
#include "plant_control.h"
#include "plant_network.h"
#include "plant_sensors.h"
#include "plant_state.h"

#include <inttypes.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "plant";
static SemaphoreHandle_t state_mutex;
static plant_state_t published_state;
static bool watering_requested;

plant_state_t plant_get_state(void)
{
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    plant_state_t copy = published_state;
    xSemaphoreGive(state_mutex);
    return copy;
}

bool plant_request_watering(void)
{
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    const bool accepted = PLANT_ENABLE_PUMP && !watering_requested &&
        published_state.soil_valid && published_state.soil_percent < PLANT_WET_THRESHOLD &&
        published_state.water_valid && published_state.water_available &&
        !published_state.pump_on && published_state.cooldown_remaining_ms == 0;
    if (accepted) {
        watering_requested = true;
    }
    xSemaphoreGive(state_mutex);
    return accepted;
}

static void init_output(gpio_num_t pin)
{
    ESP_ERROR_CHECK(gpio_set_level(pin, 0));
    ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));
}

static void log_state(const plant_state_t *state)
{
    if (state->soil_raw_valid) {
        ESP_LOGI(TAG, "Soil ADC: %d%s", state->soil_raw,
                 state->soil_valid ? "" : " (uncalibrated or out of range)");
    }
    if (state->soil_valid) {
        ESP_LOGI(TAG, "Relative soil moisture: %.1f%%", state->soil_percent);
    }
    if (state->air_valid) {
        ESP_LOGI(TAG, "Air: %.1f C, %.1f%% RH", state->temperature_c, state->humidity_percent);
    }
    if (state->light_valid) {
        ESP_LOGI(TAG, "Light: %.1f lux", state->light_lux);
    }
    ESP_LOGI(TAG, "Water: %s | Pump: %s | Fan: %s | Uptime: %" PRIu64 " ms",
             !state->water_valid ? "unknown" : state->water_available ? "available" : "low",
             state->pump_on ? "ON" : "OFF", state->fan_on ? "ON" : "OFF", state->uptime_ms);
}

void app_main(void)
{
    /* Active-high driver inputs must have physical pull-down resistors. */
    init_output(PLANT_PIN_PUMP);
    init_output(PLANT_PIN_FAN);
    state_mutex = xSemaphoreCreateMutex();
    configASSERT(state_mutex);
    plant_sensors_init();
    plant_network_start();

    ESP_LOGI(TAG, "Smart plant monitor ready. Pump=%s, fan=%s",
             PLANT_ENABLE_PUMP ? "enabled" : "disabled", PLANT_ENABLE_FAN ? "enabled" : "disabled");

    plant_control_t control = {
        .cooldown_until_ms = (uint64_t)(esp_timer_get_time() / 1000) + PLANT_STARTUP_DELAY_MS,
    };
    bool fan_on = false;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        plant_state_t state = {0};
        plant_sensors_read(&state);
        state.uptime_ms = esp_timer_get_time() / 1000;

        xSemaphoreTake(state_mutex, portMAX_DELAY);
        bool manual_request = watering_requested;
        watering_requested = false;
        xSemaphoreGive(state_mutex);

        plant_control_update(&control, state.uptime_ms, PLANT_ENABLE_PUMP,
                             state.soil_valid, state.soil_percent,
                             state.water_valid && state.water_available, manual_request);
        state.pump_on = control.pump_on;
        if (control.cooldown_until_ms > state.uptime_ms) {
            state.cooldown_remaining_ms = control.cooldown_until_ms - state.uptime_ms;
        }

        if (!PLANT_ENABLE_FAN || !state.air_valid || state.temperature_c <= PLANT_FAN_OFF_C) {
            fan_on = false;
        } else if (state.temperature_c >= PLANT_FAN_ON_C) {
            fan_on = true;
        }
        state.fan_on = fan_on;
        ESP_ERROR_CHECK(gpio_set_level(PLANT_PIN_PUMP, state.pump_on));
        ESP_ERROR_CHECK(gpio_set_level(PLANT_PIN_FAN, state.fan_on));

        xSemaphoreTake(state_mutex, portMAX_DELAY);
        published_state = state;
        xSemaphoreGive(state_mutex);
        log_state(&state);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PLANT_SAMPLE_INTERVAL_MS));
    }
}
