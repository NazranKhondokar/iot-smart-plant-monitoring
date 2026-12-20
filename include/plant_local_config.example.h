#pragma once

/* Turn on each input only after connecting and verifying it. */
#define PLANT_ENABLE_SOIL 0
#define PLANT_ENABLE_AHT20 0
#define PLANT_ENABLE_WATER_LEVEL 0
#define PLANT_ENABLE_LIGHT 0

/* Leave the actuators disabled through sensor calibration and dry runs. */
#define PLANT_ENABLE_PUMP 0
#define PLANT_ENABLE_FAN 0
#define PLANT_SOIL_DRY_RAW -1
#define PLANT_SOIL_WET_RAW -1

/* Empty SSID runs offline. Keep the actual local config private. */
#define PLANT_WIFI_SSID ""
#define PLANT_WIFI_PASSWORD ""
#define PLANT_API_TOKEN ""
