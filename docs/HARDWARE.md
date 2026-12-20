# Hardware and wiring

This design starts with the classic ESP32-WROOM boards, breadboards, terminal adapters, jumper wires, and USB cables from the equipment photo. Confirm the exact board and pin labels before wiring. One board is sufficient. The second can serve as a development spare.

## Buying list

| Qty | Component | Stage | Selection notes |
| --- | --- | --- | --- |
| 1 | Capacitive analog soil moisture sensor | 1 | 3.3 V operation and analog output within ESP32 limits, such as SEN0193 |
| 1 | AHT20 breakout | 1 | Air temperature and relative humidity; I2C; 3.3 V-compatible |
| 1 | Reservoir float switch | 2 | Dry contact that is closed at sufficient water and opens at low water |
| 1 | 100 kΩ resistor | 1 | Pulls disconnected soil analog input toward ground |
| 2 | 4.7 kΩ resistors | 1 | I2C pull-ups to 3.3 V if the breakouts do not already provide them |
| 1 | Small 5 V DC submersible pump | 3 | Rated for the water reservoir and tubing |
| 1 | 3.3 V logic-compatible MOSFET driver module | 3 | Active-high input, rated above pump startup current, with flyback protection |
| 1 | 10 kΩ resistor | 3 | Pump input pull-down if absent on the driver |
| 1 | Flexible tubing and reservoir | 3 | Size to fit the pump outlet |
| 1 | Regulated 5 V power adapter | 3 | Current rating sufficient for the selected loads and their startup current |
| 1 | BH1750 breakout | 4 | Optional ambient light sensor, address 0x23, compatible with 3.3 V I2C |
| 1 | 5 V cooling fan | 4 | Optional greenhouse ventilation |
| 1 | Additional MOSFET driver and 10 kΩ resistor | 4 | Fan, with the same logic and protection requirements |
| 1 | Multimeter | All | Verify voltage, continuity and polarity |
| 1 | 20×4 I2C LCD | Later | Select a 3.3 V-compatible interface/backpack or a suitable bidirectional level shifter |

Additional features from the original report, including SIM800L SMS, PIR motion sensing, DS18B20 soil temperature and a controlled grow light, can be added as separate modules. They are outside the current firmware's supported hardware. The AHT20 provides the humidity reading that was missing from the original DS18B20-only design.

## GPIO plan

The numbers below refer to GPIO labels, not physical header positions. Check the exact ESP32-WROOM pinout. Use these assignments consistently with `include/plant_config.h`.

| Device | Pins on device | ESP32 connection |
| --- | --- | --- |
| Soil sensor | VCC / GND / AOUT | 3V3 / GND / GPIO34 (ADC1 CH6) |
| AHT20 | VCC / GND / SDA / SCL | 3V3 / GND / GPIO21 / GPIO22 |
| BH1750 | VCC / GND / SDA / SCL / ADDR (if exposed) | 3V3 / GND / GPIO21 / GPIO22 / GND for address 0x23 |
| Float switch | Dry contact | GPIO27 and GND |
| Pump driver | IN / logic GND | GPIO25 / GND |
| Fan driver | IN / logic GND | GPIO26 / GND |
| Pump and fan power | Driver load supply | Separate regulated 5 V supply rated for loads |
| USB cable | ESP32 USB port | Computer or suitable regulated USB power |

GPIO34 is input-only and uses ADC1 so moisture sensing can coexist with Wi-Fi. Connect a 100 kΩ pull-down from GPIO34 to GND for a defined reading when the sensor output is unplugged; calibrate with this resistor fitted. Confirm the sensor signal stays within the ESP32 input range. Place I2C pull-ups on SDA and SCL to **3.3 V**, accounting for any pull-ups already present on breakouts. Keep sensor wires short for the initial prototype.

The float switch uses the internal pull-up on GPIO27. Test continuity with the float at each physical position and orient the switch so sufficient water closes the contact. An open circuit, including an unplugged switch, is interpreted as low water. A shorted switch cannot be distinguished from sufficient water, so inspect its wiring routinely.

## Power and actuator safety

- Start with one ESP32 powered through its USB port and low-current sensors on 3.3 V. Keep the two loose lithium-ion cells in the photo disconnected. They are unnecessary for bring-up.
- Never apply 5 V to an ESP32 GPIO or connect a motor directly to a GPIO pin. Verify the input and output voltage of the exact purchased modules.
- Use a separate regulated motor supply with a common ground to the ESP32. Wire the pump and fan through suitable active-high MOSFET driver modules. Ensure flyback protection is installed for inductive loads. Do not pass motor current through the ESP32 or breadboard power rails.
- Fit pull-down resistors at the driver inputs so the loads remain off during ESP32 reset, boot or unplugging. Confirm GPIO25 and GPIO26 low means OFF before connecting the loads.
- Keep electronics dry and raised above the reservoir, provide strain relief, and disconnect power before wiring. The first pump tests must be supervised with the pump submerged as specified by its manufacturer.

The firmware defaults to both outputs OFF and refuses watering without valid calibrated moisture and sufficient water. It does not replace safe electrical design, a physical power disconnect or independent hardware protection against a stuck driver.

## Reference material

- [Espressif ESP32 DevKitC board documentation](https://docs.espressif.com/projects/esp-idf/en/v4.2.4/esp32/hw-reference/esp32/get-started-devkitc.html)
- [ESP-IDF ADC one-shot driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html) and [I2C master driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2c.html)
- [DFRobot capacitive soil sensor dimensions and electrical specifications](https://wiki.dfrobot.com/sen0193/)
- [AHT20 manufacturer datasheet](https://cdn-learn.adafruit.com/assets/assets/000/091/676/original/AHT20-datasheet-2020-4-16.pdf)
- [MOSFET driver and inductive protection example](https://learn.adafruit.com/adafruit-mosfet-driver)
- [CPSC guidance on loose lithium-ion cells](https://www.cpsc.gov/Newsroom/News-Releases/2021/CPSC-Issues-Consumer-Safety-Warning-Serious-Injury-or-Death-Can-Occur-if-Lithium-Ion-Battery-Cells-Are-Separated-from-Battery-Packs-and-Used-to-Power-Devices)
