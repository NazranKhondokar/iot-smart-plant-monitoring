# Build and commissioning plan

## Objective and scope

Develop a working ESP32 plant monitor and safe automatic irrigation prototype using the parts on hand and the purchase list in [HARDWARE.md](HARDWARE.md). Build the Android interface in its own project against the [API contract](API.md). Start with one plant and a small reservoir.

The original academic report provides project context and a prototype concept. This implementation uses a consistent ESP32-WROOM pin assignment, capacitive soil probe, AHT20 air sensor, and float switch. It uses ESP32 Wi-Fi with local control independent of the Android phone.

## Milestones

| Stage | Work | Acceptance check |
| --- | --- | --- |
| 0. Board | USB, PlatformIO build, flash, serial monitor | Boots repeatedly and logs both actuators OFF |
| 1. Sensing | Connect soil sensor and AHT20 individually; calibrate soil values | Raw moisture changes between dry and wet soil; plausible temperature and humidity |
| 2. Water level | Wire reservoir float switch; observe both states | Empty tank and disconnected switch report low water |
| 3. Irrigation | Add external pump driver, regulated supply and tubing; first test with a dummy load | Output is active only with valid sensor, sufficient water and completed cooldown; stops within the specified control window |
| 4. Environment | Optional BH1750 and cooling fan | Light changes with illumination; fan toggles at temperature thresholds |
| 5. IoT | Configure local Wi-Fi and validate HTTP endpoints | Client reads JSON; invalid requests denied; local watering continues while disconnected |
| 6. Android | Separate project uses versioned API | Phone shows measurements, connection age, pump state and authorized watering requests |
| 7. Field test | Enclose electronics, fit tubing, supervise the complete system, adjust thresholds for plant | Actual watering wets the soil without spills, reservoir is protected, restart is safe |

## Configuration and calibration

1. Copy `include/plant_local_config.example.h` to `include/plant_local_config.h`.
2. Set `PLANT_ENABLE_SOIL` to `1`, leave the calibration constants at `-1`, and keep `PLANT_ENABLE_PUMP` set to `0`. Connect the soil probe as described in the hardware guide. Rebuild, upload and monitor at 115200 baud.
3. Measure several readings in dry target soil and record the representative raw ADC value. Repeat using wet target soil after water has drained to the condition you want to represent as 100%. Keep the probe's electronic section dry. Avoid ADC saturation at either endpoint.
4. Enter the measured values as `PLANT_SOIL_DRY_RAW` and `PLANT_SOIL_WET_RAW`. Either direction of variation is supported. Values must be separated by at least 100 raw ADC counts and within 11–4084. Rebuild and confirm that the serial monitor now reports a relative moisture percentage.
5. Enable `PLANT_ENABLE_AHT20` and check temperature and humidity. For additional light measurements, wire the BH1750 and enable `PLANT_ENABLE_LIGHT`.
6. Enable `PLANT_ENABLE_WATER_LEVEL` only after wiring the float switch. Confirm low water and sufficient water, including unplugging the contact. With the pump power disconnected, enable the pump flag and verify the output with a multimeter or a safe indicator first.
7. Once all interlocks pass, connect the actual pump to its driver and load-rated supply. Keep the plant and reservoir under supervision. Measure flow and adjust the watering duration, thresholds and interval before unattended operation.

The moisture percentage is a relative calibration of the selected soil sensor. It is not a laboratory measurement of volumetric water content. Each plant and soil type can need different thresholds.

## Default automation behavior

| Rule | Default | Rationale |
| --- | --- | --- |
| Sampling | Every 1 second | Refresh sensor and control state |
| Pump startup delay | 30 seconds | Allow sensors and power to stabilize after reboot |
| Automatic start | Moisture below 30% for 3 consecutive eligible samples | Reduce triggers from short fluctuations |
| Pump stop | Moisture at or above 45%, invalid moisture, low or unknown water level, or run timeout | Limit excessive watering and protect the pump |
| Pump target run limit | 5 seconds | Short supervised watering burst |
| Cooldown after pump stops | 5 minutes | Give water time to soak into the soil before a new burst |
| Fan start | Air temperature at or above 30 °C | Optional cooling |
| Fan stop | Air temperature at or below 28 °C or invalid temperature | Hysteresis and fault behavior |

These are engineering starting values, not plant-specific recommendations. The pump cutoff is evaluated in the sampling loop, so physical run time can exceed the five-second target by a sampling interval and sensor-read latency. Use an independent hardware cutoff for a strict runtime guarantee. The cooldown and manual-request queue are in RAM and reset when the ESP32 restarts. The startup delay then applies again.

## Verification checklist

- [ ] Compile the default firmware and upload with no hardware attached except USB.
- [ ] Reset repeatedly; verify both output pins remain low and observe external driver inputs.
- [ ] Verify raw soil readings and independent dry/wet calibration.
- [ ] Unplug the soil probe; confirm the pull-down makes moisture invalid and pump stays off.
- [ ] Confirm float state, then unplug the switch and observe low water.
- [ ] Disconnect AHT20; verify readings become unavailable and fan turns off.
- [ ] Simulate dry readings and adequate water; verify pump start, timed stop, cooldown and wet threshold on a dummy load.
- [ ] While pump output is active, open the reservoir switch; verify the pump turns off during the next control update.
- [ ] Configure Wi-Fi; verify the status endpoint and reconnect after a temporary network outage.
- [ ] Verify manual watering rejects a missing or incorrect token; test a valid request with interlocks satisfied and dummy load connected.
- [ ] Test cooling hysteresis and measured light response if enabled.
- [ ] Test real pump, fan and power supply while supervised. Check supply voltage and startup current, water flow and enclosure placement.

## Deliverables and later work

- ESP32 firmware source, PlatformIO build configuration and reproducible bring-up instructions.
- Wiring, bill of materials, firmware feature flags and Android HTTP API contract.
- Host tests for irrigation decisions and a hardware commissioning checklist.
- Future hardware: LCD for local readings, optional DS18B20 for soil temperature, PIR intrusion sensing, and SIM800L/SMS if a compatible cellular network and power circuit are available.
- Future connectivity: persistent telemetry storage and authenticated TLS-based remote access if the system must be accessible beyond the local network.

The existing ESP-IDF configuration targets 2 MB of flash, and PlatformIO is configured to match. Verify the actual board's flash capacity before changing it. The current firmware builds against PlatformIO Espressif 32 8.0.0 and ESP-IDF 6.1.0; if upgrading those dependencies, rebuild and repeat the commissioning tests.
