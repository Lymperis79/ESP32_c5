# ESP32-C5 Sensor Framework v1.1

Modular Arduino framework for the Waveshare ESP32-C5. It runs as its own Wi-Fi hotspot, or joins an existing Wi-Fi network, serves a dashboard and JSON API, optionally publishes to MQTT, and reboots itself if it freezes.

## Files

| File | Purpose |
|---|---|
| `silo_station.ino` | Main sketch, HTTP API, watchdog, `registerSensors()` (the only place to add sensors) |
| `config.h` | Device name, hotspot SSID/password, token, timings, defaults |
| `sensor.h` | `Sensor` base class + registry |
| `sensor_tfmini.h` | Benewake TFMini Plus (distance, silo level %, strength, temp) |
| `sensor_digital.h` | Digital input (float switch, door, PIR) |
| `sensor_analog.h` | Analog input (ADC raw + millivolts) |
| `net_config.h` | Wi-Fi / MQTT settings stored in flash |
| `wifi_manager.h` | Wi-Fi manager: hotspot, client mode, automatic fallback, mDNS |
| `mqtt_service.h` | MQTT client: per-sensor topics, status, commands |
| `web_ui.h` | Generic dashboard (one card per sensor) |
| `web_config.h` | Settings page (`/config`) |

The folder name must match the `.ino` name (`silo_station`) for Arduino IDE.

## Setup

1. Install the library **PubSubClient** (Nick O'Leary, 2.8+) from the Library Manager. Skip it by setting `ENABLE_MQTT 0` in `config.h`.
2. Edit `config.h` (hotspot password, device name, optional `ADMIN_TOKEN`).
3. Edit `registerSensors()` with your sensors and pins.
4. Select the ESP32-C5 board (Arduino-ESP32 core 3.3.0+) and upload.
5. First start: connect to the `SILO-01` hotspot and open `http://192.168.4.1`.

## Wi-Fi client and MQTT (settings page)

Open `http://192.168.4.1/config` (or **Settings** on the dashboard). Everything is saved in flash and the board reboots after saving.

**Wi-Fi client**
- Fill in the SSID and password: the board joins that network and the hotspot / DHCP server is switched off.
- Leave the SSID empty to go back to hotspot-only mode.
- Optional static IP, gateway, mask, DNS (empty IP = DHCP).
- Find the board on the network with `http://<DEVICE_NAME>.local` (mDNS), from the router's client list, or from the retained MQTT `info` topic. A static IP is the most reliable for an app.

**Automatic fallback (you cannot lock yourself out)**
- If the network is not reachable within 20 s after boot, or is lost for 60 s, the hotspot comes back (`192.168.4.1`) and the board retries the network every 2 minutes.
- When the network has been back for 60 s, the hotspot is switched off again.
- Timings are in `config.h`.

**MQTT** (works when the board is on a Wi-Fi network)
- Fill in host, port, user, password, topic prefix, publish interval, tick Enable.

| Topic (base = `<prefix>/<DEVICE_NAME>`) | Content |
|---|---|
| `base/status` | `online` / `offline` (retained, last-will) |
| `base/info` | `{"device","fw","ip"}` (retained, sent on connect) |
| `base/<sensor>/<measurement>` | value, e.g. `station/silo-01/silo/level` |
| `base/<sensor>/state` | full sensor JSON |
| `base/health` | health JSON every 60 s |
| `base/cmd` (subscribe) | `restart`, `get_state`, `sensor_read`, `wifi_reconnect`, `mqtt_reconnect` |
| `base/event`, `base/state` | replies to commands |

No TLS, so use a broker on your own network and set a user and password.

## API

| Endpoint | Returns |
|---|---|
| `GET /api/state` (or `/api`) | Device, health, network, all sensors with measurements and settings |
| `GET /api/sensor?id=silo` | One sensor |
| `GET /api/health` | Uptime, boots, reset reason, heap, network mode, IP, RSSI, MQTT state |
| `GET /api/set?sensor=silo&empty_cm=500&full_cm=30` | Change a sensor's settings (saved to flash) |
| `GET /api/netconfig`, `POST /api/netconfig` | Read / save Wi-Fi and MQTT settings (secrets never returned) |
| `GET /api/restart` | Reboot |

If `ADMIN_TOKEN` is set, `/api/set`, `/api/restart`, `/config` and `/api/netconfig` need `?token=<ADMIN_TOKEN>`.

**Set `ADMIN_TOKEN` whenever the board joins a shared network.** Without it, anyone on that network can open the settings page.

## Adding a new sensor

1. Create `sensor_xxx.h` with a class inheriting `Sensor`.
2. In the constructor, declare measurements (`addMeasurement`) and optional settings (`addSetting`).
3. Implement `update()` (non-blocking), call `publish(i, value)` then `touch()`.
4. Add `addSensor(new MySensor(...));` in `registerSensors()`.

The dashboard, API and MQTT topics pick it up automatically.

```cpp
#pragma once
#include "sensor.h"

class MySensor : public Sensor {
  int iTemp;
  uint32_t last = 0;
public:
  MySensor(const char* id, const char* location = "")
    : Sensor(id, "my_sensor", location) {
    iTemp = addMeasurement("temperature", "C", 1);
  }
  void begin() override { /* init hardware / I2C */ }
  void update() override {
    if (millis() - last < 1000) return;      // never block!
    last = millis();
    publish(iTemp, 21.5f);                    // real reading here
    touch();
  }
  void recover() override { /* re-init if silent */ }
};
```

## Reliability

- Task watchdog reboots if `loop()` stalls for `WDT_TIMEOUT_MS`.
- The watchdog is only fed while heap is healthy and Wi-Fi is on.
- A silent sensor gets `recover()` called every `RECOVER_MS`; if `rebootIfSilentMs` is set, the board reboots after that time.
- MQTT connection attempts use a 3 s timeout and back off up to 60 s, so a dead broker does not block the board.
- Optional daily restart (`DAILY_RESTART_MS`).
- `reset_reason`: 1 power on, 4 panic, 6 task watchdog, 15 brownout.

## Notes

- `USE_2G_ONLY = true` keeps everything on 2.4 GHz, so the hotspot is visible to all phones. A 5 GHz-only router will not work unless you set it to `false`.
- NVS setting keys are `<sensorId>_<settingKey>` and must be 15 characters or fewer.
- Sensor ids should use only letters, digits and underscore.
