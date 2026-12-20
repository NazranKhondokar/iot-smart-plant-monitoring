#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t uptime_ms;
    bool soil_raw_valid;
    int soil_raw;
    bool soil_valid;
    float soil_percent;
    bool air_valid;
    float temperature_c;
    float humidity_percent;
    bool water_valid;
    bool water_available;
    bool light_valid;
    float light_lux;
    bool pump_on;
    bool fan_on;
    uint64_t cooldown_remaining_ms;
} plant_state_t;

/* Network handlers read a consistent snapshot or queue a bounded watering request. */
plant_state_t plant_get_state(void);
bool plant_request_watering(void);
