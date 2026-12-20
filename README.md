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

## Sensor circuit connection diagram

Use one of your classic ESP32-WROOM development boards. Power it from your computer through USB and connect the sensors using the printed GPIO labels on the board or screw terminal adapter. The four ESP32 pin groups in this diagram all represent the same board.

![Pin-by-pin ESP32 wiring diagram for the capacitive soil moisture sensor, AHT20, float switch and BH1750, including the soil pull-down and shared I2C pull-ups](docs/esp32-sensor-wiring.svg)

### Pin connection checklist

| Sensor | Sensor terminal | ESP32 connection | Wire color in diagram |
| --- | --- | --- | --- |
| Capacitive soil moisture | VCC | 3V3 | Red |
| | GND | GND | Dark gray |
| | AOUT / SIG | GPIO34 (ADC1) | Orange |
| AHT20 temperature and humidity | VCC / VIN | 3V3 | Red |
| | GND | GND | Dark gray |
| | SDA | GPIO21 | Green |
| | SCL | GPIO22 | Blue |
| Reservoir float switch | Contact 1 | GPIO27 | Purple |
| | Contact 2 | GND | Dark gray |
| BH1750 light (optional) | VCC | 3V3 | Red |
| | GND | GND | Dark gray |
| | SDA | GPIO21 | Green |
| | SCL | GPIO22 | Blue |
| | ADDR (if exposed) | GND (address `0x23`) | Dark gray |

### Connecting your breadboard

1. Disconnect USB. Connect ESP32 **3V3** to the positive breadboard rail and **GND** to the negative rail. Check continuity if a rail is split into sections.
2. Connect each sensor's power and ground to these shared rails. Verify the actual pin labels on your purchased modules, since their physical order can vary.
3. Connect the soil sensor signal to **GPIO34** and a **100 kΩ resistor** between GPIO34 and GND. This gives the input a defined low reading if the probe is unplugged.
4. Connect AHT20 SDA to **GPIO21** and SCL to **GPIO22**. BH1750 shares the same two lines. Their addresses are `0x38` and `0x23`, respectively. If the breakouts do not include adequate pull-ups, add one **4.7 kΩ resistor from SDA to 3V3** and one **4.7 kΩ resistor from SCL to 3V3** for the shared bus.
5. Connect the float switch directly between **GPIO27** and GND. Orient it so the contact closes when enough water is present and opens when the reservoir is low. The firmware already enables an internal pull-up on GPIO27.
6. Reconnect USB, enable the relevant sensor in `include/plant_local_config.h`, rebuild, upload, and inspect the serial monitor. Start with the soil moisture sensor and AHT20 before adding the other sensors.

**Before powering up:** check the purchased sensor modules support 3.3 V operation and that their outputs never exceed the ESP32 input voltage limits. Connect the system using the GPIO numbers printed on the board, since physical pin positions vary between ESP32 development boards. GPIO25 and GPIO26 are reserved for the pump and fan drivers; follow the separate actuator power instructions in [Hardware and wiring](docs/HARDWARE.md) before connecting either motor.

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
