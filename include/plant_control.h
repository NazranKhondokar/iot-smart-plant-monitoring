#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool pump_on;
    unsigned dry_samples;
    uint64_t started_ms;
    uint64_t cooldown_until_ms;
} plant_control_t;

void plant_control_update(plant_control_t *control, uint64_t now_ms,
                          bool enabled, bool soil_valid, float soil_percent,
                          bool water_available, bool manual_request);
