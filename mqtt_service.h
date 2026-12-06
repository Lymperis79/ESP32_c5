#ifndef ESP32C5_MQTT_SERVICE_H
#define ESP32C5_MQTT_SERVICE_H
#include <WiFi.h>
#include "config.h"
#include "net_config.h"
#include "sensor.h"

// Implemented in the .ino
String stateJson();
String sensorJson(Sensor* s);
String healthFields();

// ============================================================
//  MQTT client (needs library "PubSubClient" by Nick O'Leary, 2.8+)
//  Active only when enabled in /config AND the board is on a Wi-Fi network.
//
//  Topics (base = <prefix>/<DEVICE_NAME>):
//    base/status                 "online" / "offline" (retained, last-will)
//    base/info                   {"device","fw","ip"} (retained, on connect)
//    base/<sensor>/<measurement> value, every <interval> seconds
//    base/<sensor>/state         full sensor JSON, every <interval> seconds
//    base/health                 health JSON every 60 s
//    base/cmd                    (subscribed) restart | get_state |
//                                sensor_read | wifi_reconnect | mqtt_reconnect
//    base/event, base/state      replies to commands
// ============================================================

#if ENABLE_MQTT
#include <PubSubClient.h>
#include <esp_task_wdt.h>

inline WiFiClient   mqttNet;
inline PubSubClient mqttClient(mqttNet);

inline uint32_t mqttLastAttempt = 0;
inline uint32_t mqttBackoff     = 5000;
inline uint32_t mqttLastPub     = 0;
inline uint32_t mqttLastHealth  = 0;
inline bool     mqttForce       = false;
inline String   mqttBase;

inline bool mqttActive() { return netCfg.mqttEnabled && netCfg.mqttHost.length() > 0; }

inline const char* mqttStateStr() {
  if (!mqttActive()) return "disabled";
  if (mqttClient.connected()) return "connected";
  if (WiFi.status() != WL_CONNECTED) return "waiting_wifi";
  return "disconnected";
}

inline void mqttPub(const String& sub, const String& payload, bool retain = false) {
  String t = mqttBase + "/" + sub;
  mqttClient.publish(t.c_str(), payload.c_str(), retain);
}

inline void mqttPublishSensors() {
  for (int i = 0; i < sensorN; i++) {
    Sensor* s = sensors[i];
    if (!s->ok()) continue;                         // do not publish stale data
    for (int m = 0; m < s->measN; m++) {
      float v = s->meas[m].value;
      if (isnan(v)) continue;
      mqttPub(String(s->id) + "/" + s->meas[m].key, String(v, (unsigned int)s->meas[m].decimals));
    }
    mqttPub(String(s->id) + "/state", sensorJson(s));
  }
}

inline void mqttOnMessage(char* topic, byte* payload, unsigned int len) {
  String cmd;
  for (unsigned int i = 0; i < len && i < 32; i++) cmd += (char)payload[i];
  cmd.trim();
  cmd.toLowerCase();

  if (cmd == "restart") {
    mqttPub("event", "restarting");
    mqttClient.loop();
    delay(200);
    ESP.restart();
  } else if (cmd == "get_state") {
    mqttPub("state", stateJson());
  } else if (cmd == "sensor_read") {
    mqttPublishSensors();
  } else if (cmd == "wifi_reconnect") {
    mqttPub("event", "wifi_reconnect");
    WiFi.disconnect();
    WiFi.reconnect();
  } else if (cmd == "mqtt_reconnect") {
    mqttPub("event", "mqtt_reconnect");
    mqttClient.disconnect();
  }
}

inline void mqttBegin() {
  if (!mqttActive()) return;
  mqttBase = netCfg.mqttPrefix + "/" + DEVICE_NAME;
  mqttNet.setTimeout(3);                    // seconds: a dead broker must not block the loop for long
  mqttClient.setServer(netCfg.mqttHost.c_str(), (uint16_t)netCfg.mqttPort);
  mqttClient.setBufferSize(4096);
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(3);
  mqttClient.setCallback(mqttOnMessage);
}

inline bool mqttConnectNow() {
  String will = mqttBase + "/status";
  bool ok;
  if (netCfg.mqttUser.length())
    ok = mqttClient.connect(DEVICE_NAME, netCfg.mqttUser.c_str(), netCfg.mqttPass.c_str(),
                            will.c_str(), 1, true, "offline");
  else
    ok = mqttClient.connect(DEVICE_NAME, will.c_str(), 1, true, "offline");
  if (!ok) return false;

  mqttClient.subscribe((mqttBase + "/cmd").c_str());
  mqttPub("status", "online", true);
  mqttPub("info", String("{\"device\":\"") + DEVICE_NAME + "\",\"fw\":\"" + FW_VERSION +
                  "\",\"ip\":\"" + WiFi.localIP().toString() + "\"}", true);
  mqttForce = true;                         // publish everything right away
  mqttLastHealth = 0;
  return true;
}

inline void mqttLoop() {
  if (!mqttActive()) return;
  if (WiFi.status() != WL_CONNECTED) return;

  if (!mqttClient.connected()) {
    if (millis() - mqttLastAttempt >= mqttBackoff) {
      mqttLastAttempt = millis();
      esp_task_wdt_reset();                 // connect may block up to ~3 s
      bool ok = mqttConnectNow();
      esp_task_wdt_reset();
      mqttBackoff = ok ? 5000 : min<uint32_t>(mqttBackoff * 2, 60000);
    }
    return;
  }

  mqttClient.loop();

  uint32_t interval = (uint32_t)max(1, netCfg.mqttInterval) * 1000UL;
  if (mqttForce || millis() - mqttLastPub >= interval) {
    mqttForce = false;
    mqttLastPub = millis();
    mqttPublishSensors();
  }
  if (mqttLastHealth == 0 || millis() - mqttLastHealth >= 60000UL) {
    mqttLastHealth = millis();
    mqttPub("health", "{" + healthFields() + "}");
  }
}

#else  // ENABLE_MQTT == 0 : stubs so the rest of the code still compiles

inline bool        mqttActive() { return false; }
inline const char* mqttStateStr() { return "disabled"; }
inline void        mqttBegin() {}
inline void        mqttLoop() {}

#endif

#endif  // ESP32C5_MQTT_SERVICE_H
