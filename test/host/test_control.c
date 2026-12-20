#include <assert.h>
#include <stdio.h>
#include "plant_config.h"
#include "plant_control.h"

static void check_unsafe_inputs(void)
{
    plant_control_t c = {0};
    plant_control_update(&c, 0, false, true, 10, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, 1000, true, false, 10, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, 2000, true, true, 10, false, true);
    assert(!c.pump_on);
    plant_control_update(&c, 3000, true, true, PLANT_WET_THRESHOLD, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, 4000, true, true, -1, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, 5000, true, true, 101, true, true);
    assert(!c.pump_on);
}

static void check_automatic_cycle(void)
{
    plant_control_t c = {0};
    for (unsigned sample = 0; sample < PLANT_DRY_SAMPLES; sample++) {
        plant_control_update(&c, sample * 1000, true, true, 20, true, false);
        assert(c.pump_on == (sample == PLANT_DRY_SAMPLES - 1));
    }
    const uint64_t end = c.started_ms + PLANT_PUMP_MAX_MS;
    plant_control_update(&c, end - 1, true, true, 20, true, false);
    assert(c.pump_on);
    plant_control_update(&c, end, true, true, 20, true, false);
    assert(!c.pump_on);
    assert(c.cooldown_until_ms == end + PLANT_PUMP_COOLDOWN_MS);
    plant_control_update(&c, c.cooldown_until_ms - 1, true, true, 20, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, c.cooldown_until_ms, true, true, 20, true, true);
    assert(c.pump_on);
}

static void check_early_stop_and_startup(void)
{
    plant_control_t c = { .cooldown_until_ms = PLANT_STARTUP_DELAY_MS };
    plant_control_update(&c, 0, true, true, 20, true, true);
    assert(!c.pump_on);
    plant_control_update(&c, PLANT_STARTUP_DELAY_MS, true, true, 20, true, true);
    assert(c.pump_on);
    plant_control_update(&c, PLANT_STARTUP_DELAY_MS + 1, true, true, 20, false, false);
    assert(!c.pump_on);
    uint64_t ready = c.cooldown_until_ms;
    plant_control_update(&c, ready, true, true, 20, true, true);
    assert(c.pump_on);
    plant_control_update(&c, ready + 1, true, false, 20, true, false);
    assert(!c.pump_on);
    ready = c.cooldown_until_ms;
    plant_control_update(&c, ready, true, true, 20, true, true);
    assert(c.pump_on);
    plant_control_update(&c, ready + 1, true, true, PLANT_WET_THRESHOLD, true, false);
    assert(!c.pump_on);
}

static void check_consecutive_dry_samples(void)
{
    plant_control_t c = {0};
    plant_control_update(&c, 0, true, true, 20, true, false);
    assert(c.dry_samples == 1);
    plant_control_update(&c, 1000, true, true, 35, true, false);
    assert(c.dry_samples == 0);
    plant_control_update(&c, 2000, true, true, 20, true, false);
    assert(!c.pump_on);
    plant_control_update(&c, 3000, true, true, 20, true, false);
    assert(!c.pump_on);
    plant_control_update(&c, 4000, true, true, 20, true, false);
    assert(c.pump_on);
    plant_control_update(&c, 5000, false, true, 20, true, false);
    assert(!c.pump_on);
}

int main(void)
{
    check_unsafe_inputs();
    check_automatic_cycle();
    check_early_stop_and_startup();
    check_consecutive_dry_samples();
    puts("Irrigation policy tests passed");
    return 0;
}
