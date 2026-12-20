# IoT Smart Plant Monitoring

ESP32 firmware for a smart plant care system. It monitors soil moisture, air temperature and humidity, reservoir water availability, and ambient light. The ESP32 can operate a water pump and cooling fan autonomously and provide the latest readings to a separately developed Android application over Wi-Fi.

## Project status

The firmware uses the existing PlatformIO `upesy_wroom` environment and ESP-IDF in C. All sensor features and powered actuators are disabled in the default configuration, so the first firmware can run on a bare board over USB. Enable each feature as its hardware is connected and tested.

| Function | Implementation |
| --- | --- |
| ESP32 serial bring-up | Firmware ready |
| Capacitive soil sensor | ADC1 raw reading and configurable dry/wet calibration |
| Air temperature and humidity | AHT20 over I2C, with checksum validation |
| Reservoir | Float switch wired fail-open for low water |
| Ambient light | Optional BH1750 over I2C |
| Irrigation | Bounded pump bursts, dry threshold, cooldown and reservoir interlock |
| Cooling | Optional fan with temperature hysteresis |
| Android integration | Local Wi-Fi HTTP JSON API with optional authorized watering request |
| Local LCD, GSM SMS, DS18B20 and PIR | Future expansion after the core hardware is validated |

Hardware measurements, electrical compatibility of the purchased modules, and Wi-Fi interoperability must be verified on the assembled device.

Software verification completed during project preparation: the default USB-safe firmware builds successfully in PlatformIO, an all-features configuration was compiled to check firmware size and integration, and the host irrigation-policy tests pass. No firmware has been uploaded to the physical ESP32 yet.

## Documentation

- [Hardware and wiring](docs/HARDWARE.md) — available parts, buying list, GPIO assignments and power requirements.
- [Build and commissioning plan](docs/PLAN.md) — bring-up order, calibration, automation and acceptance tests.
- [Android API contract](docs/API.md) — endpoints, JSON properties, error handling and network setup.

## Start with the ESP32 you already own

1. Open this inner `iot-smart-plant-monitoring` directory in VS Code with the PlatformIO extension. Select the `upesy_wroom` environment.
2. Connect one ESP32 with a data-capable USB cable. Confirm it is a classic ESP32-WROOM board and identify its serial port.
3. Use PlatformIO **Build**, **Upload**, and **Monitor** in that order. The equivalent terminal commands are:

   ```sh
   pio run
   pio device list
   pio run -t upload
   pio device monitor -b 115200
   ```

   If `pio` is unavailable in the terminal, use the PlatformIO extension or the executable at `~/.platformio/penv/bin/pio`.
4. Confirm the serial monitor reports `Smart plant monitor ready`, offline mode, and both actuators OFF. Disconnect USB before adding hardware.
5. Copy `include/plant_local_config.example.h` to `include/plant_local_config.h`. Enable one sensor at a time. Leave the other features disabled until their wiring has been validated. Rebuild and upload after changing the local settings. When first creating the optional header, use PlatformIO **Clean** before building so the new header is picked up.

The local configuration file is excluded by `.gitignore` because it may contain Wi-Fi credentials and an API token. Never share it, your compiled binary, or logs containing network credentials publicly.

## Architecture

```mermaid
flowchart LR
    SOIL[Soil moisture ADC1] --> MCU[ESP32 firmware]
    AIR[AHT20 air sensor] --> MCU
    WATER[Reservoir float switch] --> MCU
    LIGHT[BH1750 light sensor] --> MCU
    MCU --> PUMP[Pump MOSFET driver]
    MCU --> FAN[Fan MOSFET driver]
    MCU --> SERIAL[USB serial monitor]
    MCU <-->|Local Wi-Fi HTTP API| APP[Separate Android project]
```

The ESP32 makes watering decisions locally, including when Wi-Fi is unavailable. The Android application can retrieve measurements and request a bounded watering cycle. Wi-Fi setup requires an available 2.4 GHz network. Internet-wide monitoring can be designed later with a secured cloud/MQTT service.

## Project structure

```text
iot-smart-plant-monitoring/
├── platformio.ini           # ESP32 PlatformIO environment
├── CMakeLists.txt            # ESP-IDF entry point
├── include/
│   ├── plant_config.h       # GPIO and control defaults
│   ├── plant_local_config.example.h
│   └── plant_*.h            # Firmware interfaces
├── src/
│   ├── main.c               # Sampling, actuator outputs and serial logging
│   ├── plant_sensors.c      # ADC, I2C and reservoir sensing
│   ├── plant_control.c      # Independent irrigation policy
│   └── plant_network.c      # Wi-Fi and HTTP API
├── docs/                    # Hardware, roadmap and API contract
└── test/host/               # Host-side irrigation policy tests
```

## Control policy tests

Run the host-side tests without connecting sensors or an ESP32:

```sh
cc -std=c11 -Wall -Wextra -Werror -Iinclude src/plant_control.c test/host/test_control.c -o /tmp/plant-control-test
/tmp/plant-control-test
```

These tests verify the watering policy separately from the electrical hardware. Follow the [commissioning plan](docs/PLAN.md) before connecting the real pump.
