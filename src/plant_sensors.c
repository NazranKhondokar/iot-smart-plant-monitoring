#include "plant_sensors.h"
#include "plant_config.h"

#include <stdlib.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "sensors";
static adc_oneshot_unit_handle_t soil_adc;
static adc_channel_t soil_channel;
static i2c_master_dev_handle_t aht20;
static i2c_master_dev_handle_t bh1750;
static bool aht20_initialized;
static bool bh1750_initialized;
static bool water_input_ready;

static void init_soil(void)
{
    adc_unit_t unit_id;
    if (adc_oneshot_io_to_channel(PLANT_PIN_SOIL, &unit_id, &soil_channel) != ESP_OK ||
        unit_id != ADC_UNIT_1) {
        ESP_LOGE(TAG, "Soil pin must be an ADC1 channel");
        return;
    }
    adc_oneshot_unit_init_cfg_t unit = { .unit_id = ADC_UNIT_1 };
    adc_oneshot_chan_cfg_t channel = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };

    if (adc_oneshot_new_unit(&unit, &soil_adc) != ESP_OK) {
        ESP_LOGE(TAG, "Cannot initialize ADC1");
        return;
    }
    if (adc_oneshot_config_channel(soil_adc, soil_channel, &channel) != ESP_OK) {
        adc_oneshot_del_unit(soil_adc);
        soil_adc = NULL;
        ESP_LOGE(TAG, "Cannot configure soil ADC input");
    }
}

static void init_i2c(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t config = {
        .i2c_port = -1,
        .sda_io_num = PLANT_PIN_SDA,
        .scl_io_num = PLANT_PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&config, &bus) != ESP_OK) {
        ESP_LOGE(TAG, "Cannot initialize I2C bus");
        return;
    }

    i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .scl_speed_hz = 100000,
    };
    if (PLANT_ENABLE_AHT20) {
        device.device_address = 0x38;
        if (i2c_master_bus_add_device(bus, &device, &aht20) != ESP_OK) {
            ESP_LOGE(TAG, "Cannot add AHT20 device");
        }
    }
    if (PLANT_ENABLE_LIGHT) {
        device.device_address = 0x23;
        if (i2c_master_bus_add_device(bus, &device, &bh1750) != ESP_OK) {
            ESP_LOGE(TAG, "Cannot add BH1750 device");
        }
    }
    vTaskDelay(pdMS_TO_TICKS(100));
}

void plant_sensors_init(void)
{
    if (PLANT_ENABLE_SOIL) {
        init_soil();
    }
    if (PLANT_ENABLE_AHT20 || PLANT_ENABLE_LIGHT) {
        init_i2c();
    }
    if (PLANT_ENABLE_WATER_LEVEL) {
        gpio_config_t input = {
            .pin_bit_mask = 1ULL << PLANT_PIN_WATER_LEVEL,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        water_input_ready = gpio_config(&input) == ESP_OK;
    }
}

static void read_soil(plant_state_t *state)
{
    if (!soil_adc) {
        return;
    }
    int total = 0;
    for (int i = 0; i < 8; i++) {
        int raw;
        if (adc_oneshot_read(soil_adc, soil_channel, &raw) != ESP_OK) {
            return;
        }
        total += raw;
    }
    state->soil_raw = total / 8;
    state->soil_raw_valid = true;

    const int dry = PLANT_SOIL_DRY_RAW;
    const int wet = PLANT_SOIL_WET_RAW;
    if (dry <= 10 || dry >= 4085 || wet <= 10 || wet >= 4085 ||
        abs(dry - wet) < 100 || state->soil_raw <= 10 || state->soil_raw >= 4085) {
        return;
    }
    float percent = 100.0f * (state->soil_raw - dry) / (wet - dry);
    if (percent < 0.0f) {
        percent = 0.0f;
    } else if (percent > 100.0f) {
        percent = 100.0f;
    }
    state->soil_percent = percent;
    state->soil_valid = true;
}

static uint8_t aht20_crc(const uint8_t *bytes, size_t length)
{
    uint8_t crc = 0xff;
    for (size_t i = 0; i < length; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static bool prepare_aht20(void)
{
    const uint8_t status_command = 0x71;
    const uint8_t init_command[] = {0xbe, 0x08, 0x00};
    uint8_t status;
    if (i2c_master_transmit(aht20, &status_command, 1, 50) != ESP_OK ||
        i2c_master_receive(aht20, &status, 1, 50) != ESP_OK) {
        return false;
    }
    if (!(status & 0x08)) {
        if (i2c_master_transmit(aht20, init_command, sizeof(init_command), 50) != ESP_OK) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

static void read_air(plant_state_t *state)
{
    if (!aht20) {
        return;
    }
    if (!aht20_initialized) {
        aht20_initialized = prepare_aht20();
        if (!aht20_initialized) {
            return;
        }
    }
    const uint8_t trigger[] = {0xac, 0x33, 0x00};
    uint8_t data[7];
    if (i2c_master_transmit(aht20, trigger, sizeof(trigger), 50) != ESP_OK) {
        aht20_initialized = false;
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(90));
    for (int attempt = 0; attempt < 4; attempt++) {
        if (i2c_master_receive(aht20, data, sizeof(data), 50) != ESP_OK) {
            break;
        }
        if (data[0] & 0x80) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (!(data[0] & 0x08) || aht20_crc(data, 6) != data[6]) {
            break;
        }
        uint32_t humidity = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
        uint32_t temperature = ((uint32_t)(data[3] & 0x0f) << 16) | ((uint32_t)data[4] << 8) | data[5];
        state->humidity_percent = humidity * 100.0f / 1048576.0f;
        state->temperature_c = temperature * 200.0f / 1048576.0f - 50.0f;
        state->air_valid = true;
        return;
    }
    aht20_initialized = false;
}

static void read_light(plant_state_t *state)
{
    if (!bh1750) {
        return;
    }
    if (!bh1750_initialized) {
        const uint8_t continuous_high_resolution = 0x10;
        if (i2c_master_transmit(bh1750, &continuous_high_resolution, 1, 50) != ESP_OK) {
            return;
        }
        bh1750_initialized = true;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    uint8_t data[2];
    if (i2c_master_receive(bh1750, data, sizeof(data), 50) != ESP_OK) {
        bh1750_initialized = false;
        return;
    }
    state->light_lux = (((uint16_t)data[0] << 8) | data[1]) / 1.2f;
    state->light_valid = true;
}

void plant_sensors_read(plant_state_t *state)
{
    read_soil(state);
    read_air(state);
    read_light(state);
    if (water_input_ready) {
        state->water_valid = true;
        /* Closed with sufficient water. An open or unplugged switch reports low water. */
        state->water_available = gpio_get_level(PLANT_PIN_WATER_LEVEL) == 0;
    }
}
