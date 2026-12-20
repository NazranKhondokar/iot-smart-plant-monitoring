#pragma once

/* Copy plant_local_config.example.h to plant_local_config.h to override defaults. */
#if __has_include("plant_local_config.h")
#include "plant_local_config.h"
#endif

#ifndef PLANT_ENABLE_SOIL
#define PLANT_ENABLE_SOIL 0
#endif
#ifndef PLANT_ENABLE_AHT20
#define PLANT_ENABLE_AHT20 0
#endif
#ifndef PLANT_ENABLE_WATER_LEVEL
#define PLANT_ENABLE_WATER_LEVEL 0
#endif
#ifndef PLANT_ENABLE_LIGHT
#define PLANT_ENABLE_LIGHT 0
#endif
#ifndef PLANT_ENABLE_PUMP
#define PLANT_ENABLE_PUMP 0
#endif
#ifndef PLANT_ENABLE_FAN
#define PLANT_ENABLE_FAN 0
#endif

/* Set these to actual raw ADC readings measured in dry and wet target soil. */
#ifndef PLANT_SOIL_DRY_RAW
#define PLANT_SOIL_DRY_RAW -1
#endif
#ifndef PLANT_SOIL_WET_RAW
#define PLANT_SOIL_WET_RAW -1
#endif

#ifndef PLANT_WIFI_SSID
#define PLANT_WIFI_SSID ""
#endif
#ifndef PLANT_WIFI_PASSWORD
#define PLANT_WIFI_PASSWORD ""
#endif
/* Optional random shared secret (at least 16 characters) for manual watering. */
#ifndef PLANT_API_TOKEN
#define PLANT_API_TOKEN ""
#endif

/* Classic ESP32-WROOM GPIO numbers; verify the labels on the board. */
#define PLANT_PIN_SOIL 34
#define PLANT_PIN_SDA 21
#define PLANT_PIN_SCL 22
#define PLANT_PIN_WATER_LEVEL 27
#define PLANT_PIN_PUMP 25
#define PLANT_PIN_FAN 26

#define PLANT_SAMPLE_INTERVAL_MS 1000
#define PLANT_DRY_THRESHOLD 30.0f
#define PLANT_WET_THRESHOLD 45.0f
#define PLANT_DRY_SAMPLES 3
#define PLANT_STARTUP_DELAY_MS 30000
#define PLANT_PUMP_MAX_MS 5000
#define PLANT_PUMP_COOLDOWN_MS 300000
#define PLANT_FAN_ON_C 30.0f
#define PLANT_FAN_OFF_C 28.0f
