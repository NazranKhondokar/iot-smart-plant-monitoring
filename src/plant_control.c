#include "plant_control.h"
#include "plant_config.h"

void plant_control_update(plant_control_t *control, uint64_t now_ms,
                          bool enabled, bool soil_valid, float soil_percent,
                          bool water_available, bool manual_request)
{
    const bool safe = enabled && soil_valid && water_available &&
        soil_percent >= 0.0f && soil_percent <= 100.0f;

    if (control->pump_on) {
        if (!safe || soil_percent >= PLANT_WET_THRESHOLD ||
            now_ms - control->started_ms >= PLANT_PUMP_MAX_MS) {
            control->pump_on = false;
            control->cooldown_until_ms = now_ms + PLANT_PUMP_COOLDOWN_MS;
        }
        return;
    }

    if (!safe || now_ms < control->cooldown_until_ms ||
        soil_percent >= PLANT_WET_THRESHOLD) {
        control->dry_samples = 0;
        return;
    }

    if (soil_percent < PLANT_DRY_THRESHOLD) {
        if (control->dry_samples < PLANT_DRY_SAMPLES) {
            control->dry_samples++;
        }
    } else {
        control->dry_samples = 0;
    }

    if (manual_request || control->dry_samples >= PLANT_DRY_SAMPLES) {
        control->pump_on = true;
        control->started_ms = now_ms;
        control->dry_samples = 0;
    }
}
