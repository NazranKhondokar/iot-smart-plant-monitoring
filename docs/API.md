# Android Wi-Fi API contract

The ESP32 provides an HTTP JSON API over the local 2.4 GHz Wi-Fi network. The Android application lives in a separate project and consumes this versioned interface. There is no cloud dependency for this first version.

## Connection setup

Copy `include/plant_local_config.example.h` to `include/plant_local_config.h` and set `PLANT_WIFI_SSID` and `PLANT_WIFI_PASSWORD` to a trusted local network. For manual watering, also set `PLANT_API_TOKEN` to a unique random secret of at least 16 characters and no more than 120 characters. Empty SSID runs offline and an absent or invalid-length token disables manual watering. Upload the firmware and open the serial monitor. Once the device connects, it prints its IP address and the status endpoint.

The Android phone must be able to reach that address, normally by joining the same Wi-Fi network. Let the user enter the ESP32 IP/address in the app. A router DHCP reservation can keep the address stable. The ESP32 attempts to reconnect after disconnection. The firmware does not expose a public internet endpoint or implement HTTPS. Keep it on a trusted isolated network; do not forward its HTTP port to the internet. Android may require an explicit local cleartext-HTTP permission for this development connection. Use a scoped development network security configuration, and migrate to authenticated TLS for production remote access.

## Endpoints

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/api/v1/status` | Read the most recent sensor and actuator snapshot |
| POST | `/api/v1/water` | Queue a single manual watering request, subject to interlocks |

### GET /api/v1/status

Example command (substitute the address printed by the ESP32):

```sh
curl http://192.168.1.50/api/v1/status
```

Example response with sensors configured and valid (illustrative, not measured from this project):

```json
{
  "api_version": 1,
  "uptime_ms": 45000,
  "soil_raw": 2370,
  "soil_moisture_percent": 42.5,
  "temperature_c": 27.1,
  "humidity_percent": 58.2,
  "light_lux": 630.0,
  "water_available": true,
  "pump_enabled": true,
  "pump_on": false,
  "fan_enabled": false,
  "fan_on": false,
  "cooldown_remaining_ms": 0
}
```

| Field | Type | Meaning |
| --- | --- | --- |
| `api_version` | Integer | API schema version, currently 1 |
| `uptime_ms` | Integer | ESP32 uptime at snapshot creation |
| `soil_raw` | Integer or null | Averaged 12-bit ADC reading without percent conversion |
| `soil_moisture_percent` | Number or null | Relative calibrated moisture, 0 to 100 |
| `temperature_c` | Number or null | Air temperature in degrees Celsius |
| `humidity_percent` | Number or null | Air relative humidity, 0 to 100 |
| `light_lux` | Number or null | Ambient illumination from optional BH1750 |
| `water_available` | Boolean or null | Sufficient reservoir water, low water, or unknown |
| `pump_enabled` | Boolean | Firmware allows irrigation control |
| `pump_on` | Boolean | Commanded pump driver output state |
| `fan_enabled` | Boolean | Firmware allows fan control |
| `fan_on` | Boolean | Commanded fan driver output state |
| `cooldown_remaining_ms` | Integer | Remaining startup or post-watering pause |

Unavailable, disabled or invalid sensor readings are returned as `null`. Display these as unavailable and keep them distinct from zero or false. Pump and fan state represent commanded GPIO output; there is no independent motor-current or flow feedback in this version. The first snapshot may be empty until sampling begins.

### POST /api/v1/water

Send an empty body and an `Authorization: Bearer <token>` header. Use the same token configured in the ESP32 and keep it out of application logs and source control. The token is transmitted over HTTP, so only use this on a trusted development network.

```sh
curl -X POST -H 'Authorization: Bearer YOUR_DEVICE_TOKEN' http://192.168.1.50/api/v1/water
```

| HTTP result | Meaning |
| --- | --- |
| 202 | `{"accepted":true}` — queued for the next control update |
| 400 | Nonempty body rejected |
| 401 | Missing or incorrect token |
| 403 | Manual watering disabled because the token is not configured |
| 409 | `{"accepted":false,"reason":"watering_interlock"}` — current state does not permit a request |

A queued request is revalidated by the firmware using fresh sensor readings before the pump runs. It can be rejected if conditions change. Manual watering cannot override missing or invalid soil readings, excessive moisture, reservoir low water, startup/cooldown time, or a disabled pump. It uses the same bounded run as automatic irrigation. Poll status to observe the result. A POST response does not constitute proof that water flowed.

## Suggested Android client behavior

- Poll `GET /api/v1/status` every 2–5 seconds while the plant screen is active. Use a network timeout and show the last update time and an explicit disconnected state after failures.
- Display `null` values as unavailable and distinguish low water from a missing reservoir reading.
- Disable the manual watering action when the pump is disabled, already running, cooling down, soil is unavailable or above the stop threshold, or water is insufficient/unknown. The ESP32 remains the authority and rechecks every request.
- Do not automatically retry a timed-out watering POST. Fetch status first to avoid unintentionally queuing another action.
- The API carries a live snapshot, not historical readings. The Android project can store history locally or a later cloud service can ingest telemetry.
