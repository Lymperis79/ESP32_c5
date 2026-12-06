/*
 * ESP32-C5 Sensor Framework  v1.1
 * Board: Waveshare ESP32-C5 (Arduino-ESP32 core 3.3.0+)
 * Library needed for MQTT: "PubSubClient" by Nick O'Leary (2.8+)
 *   (set ENABLE_MQTT 0 in config.h if you do not want it)
 *
 * - No Wi-Fi configured: own hotspot, http://192.168.4.1
 * - Wi-Fi configured (http://<ip>/config): joins the network (hotspot off),
 *   falls back to the hotspot automatically if the network is not reachable
 * - Optional MQTT publishing + remote commands
 * - Generic dashboard + JSON API, pluggable sensor drivers
 * - Watchdog + health checks -> automatic reboot if frozen
 *
 * API:
 *   GET  /api/state                     full state (device, health, network, sensors)
 *   GET  /api/sensor?id=silo            one sensor
 *   GET  /api/health                    uptime, heap, reset reason, network, mqtt...
 *   GET  /api/set?sensor=silo&empty_cm=500&full_cm=30[&token=..]
 *   GET  /api/restart[?token=..]
 *   GET  /api/netconfig[?token=..]      Wi-Fi / MQTT settings (secrets not returned)
 *   POST /api/netconfig[?token=..]      save settings, board reboots
 *   GET  /config                        settings page
 *   GET  /api                           alias of /api/state
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <esp_system.h>

#include "config.h"
#include "sensor.h"
#include "sensor_tfmini.h"
#include "sensor_digital.h"
#include "sensor_analog.h"
#include "net_config.h"
#include "wifi_manager.h"
#include "mqtt_service.h"
#include "web_ui.h"
#include "web_config.h"

WebServer   server(80);
Preferences prefs;
int         bootCount = 0;

// ============================================================
//  SENSOR LIST - the only place you edit to add/remove sensors
// ============================================================
void registerSensors() {
  addSensor(new TFMiniPlus("silo", Serial1, /*rx*/ 4, /*tx*/ 5, "silo 1"));

  // Examples:
  // addSensor(new DigitalInput("door", 4, /*activeLow*/ true, "door"));
  // addSensor(new AnalogInput("batt", 3, "battery"));
}

// ============================================================
//  Sensor settings persistence (NVS key = "<sensorId>_<settingKey>", max 15 chars)
// ============================================================
void nvsKey(char* out, const Sensor* s, const Setting& st) {
  snprintf(out, 16, "%s_%s", s->id, st.key);
}

void loadSettings(Sensor* s) {
  for (int i = 0; i < s->setN; i++) {
    char k[16];
    nvsKey(k, s, s->sets[i]);
    s->sets[i].value = prefs.getInt(k, s->sets[i].defaultValue);
  }
}

void saveSettings(Sensor* s) {
  for (int i = 0; i < s->setN; i++) {
    char k[16];
    nvsKey(k, s, s->sets[i]);
    prefs.putInt(k, s->sets[i].value);
  }
}

// ============================================================
//  JSON builders
// ============================================================
String jsonEsc(const String& in) {
  String o;
  o.reserve(in.length() + 4);
  for (unsigned int i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

String num(float v, uint8_t decimals) {
  return isnan(v) ? String("null") : String(v, (unsigned int)decimals);
}

String sensorJson(Sensor* s) {
  String j = "{";
  j += "\"id\":\"" + String(s->id) + "\"";
  j += ",\"type\":\"" + String(s->type) + "\"";
  j += ",\"location\":\"" + String(s->location) + "\"";
  j += ",\"ok\":" + String(s->ok() ? "true" : "false");
  j += ",\"age_ms\":" + (s->hasData ? String(millis() - s->lastUpdate) : String("null"));
  j += ",\"measurements\":[";
  for (int i = 0; i < s->measN; i++) {
    if (i) j += ",";
    j += "{\"key\":\"" + String(s->meas[i].key) + "\",\"unit\":\"" + String(s->meas[i].unit) +
         "\",\"value\":" + num(s->meas[i].value, s->meas[i].decimals) + "}";
  }
  j += "],\"settings\":{";
  for (int i = 0; i < s->setN; i++) {
    if (i) j += ",";
    j += "\"" + String(s->sets[i].key) + "\":" + String(s->sets[i].value);
  }
  j += "}}";
  return j;
}

String healthFields() {
  int okCount = 0;
  for (int i = 0; i < sensorN; i++) if (sensors[i]->ok()) okCount++;
  bool linked = (WiFi.status() == WL_CONNECTED);
  String j;
  j += "\"uptime_s\":" + String(millis() / 1000);
  j += ",\"boots\":" + String(bootCount);
  j += ",\"reset_reason\":" + String((int)esp_reset_reason());
  j += ",\"free_heap\":" + String(ESP.getFreeHeap());
  j += ",\"min_free_heap\":" + String(ESP.getMinFreeHeap());
  j += ",\"net_mode\":\"" + String(netModeStr()) + "\"";
  j += ",\"ip\":\"" + netIp() + "\"";
  j += ",\"ap_active\":" + String(netApActive() ? "true" : "false");
  j += ",\"ssid\":\"" + jsonEsc(linked ? WiFi.SSID() : String("")) + "\"";
  j += ",\"rssi\":" + (linked ? String(WiFi.RSSI()) : String("null"));
  j += ",\"clients\":" + String(WiFi.softAPgetStationNum());
  j += ",\"mqtt\":\"" + String(mqttStateStr()) + "\"";
  j += ",\"sensors_total\":" + String(sensorN);
  j += ",\"sensors_ok\":" + String(okCount);
  return j;
}

String stateJson() {
  String j = "{\"device\":\"" + String(DEVICE_NAME) + "\",\"fw\":\"" + String(FW_VERSION) + "\",";
  j += healthFields();
  j += ",\"sensors\":[";
  for (int i = 0; i < sensorN; i++) {
    if (i) j += ",";
    j += sensorJson(sensors[i]);
  }
  j += "]}";
  return j;
}

// ============================================================
//  HTTP helpers
// ============================================================
void sendJson(int code, const String& body) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void sendError(int code, const char* msg) {
  sendJson(code, String("{\"error\":\"") + msg + "\"}");
}

bool authorized() {
  String t = ADMIN_TOKEN;
  if (t.length() == 0) return true;
  if (server.arg("token") == t) return true;
  sendError(401, "unauthorized");
  return false;
}

String argTrim(const char* name) {
  String s = server.arg(name);
  s.trim();
  return s;
}

bool validIp(const String& s) {
  IPAddress t;
  return t.fromString(s);
}

// ============================================================
//  Sensor settings endpoint
// ============================================================
void handleSet() {
  if (!authorized()) return;
  Sensor* s = findSensor(server.arg("sensor"));
  if (!s) { sendError(404, "unknown sensor"); return; }

  int  old[MAX_SETTINGS];
  bool changed = false;
  for (int i = 0; i < s->setN; i++) {
    old[i] = s->sets[i].value;
    if (server.hasArg(s->sets[i].key)) {
      s->sets[i].value = server.arg(s->sets[i].key).toInt();
      changed = true;
    }
  }
  if (!changed) { sendError(400, "no known setting given"); return; }

  if (!s->settingsValid()) {                 // revert on invalid values
    for (int i = 0; i < s->setN; i++) s->sets[i].value = old[i];
    sendError(400, "invalid values");
    return;
  }
  saveSettings(s);
  sendJson(200, "{\"ok\":true,\"sensor\":" + sensorJson(s) + "}");
}

void handleRestart() {
  if (!authorized()) return;
  sendJson(200, "{\"ok\":true,\"restarting\":true}");
  delay(300);
  ESP.restart();
}

// ============================================================
//  Network / MQTT settings endpoints
// ============================================================
void handleNetCfgGet() {
  if (!authorized()) return;
  String t = ADMIN_TOKEN;
  String j = "{";
  j += "\"wifi_ssid\":\"" + jsonEsc(netCfg.wifiSsid) + "\"";
  j += ",\"wifi_pass_set\":" + String(netCfg.wifiPass.length() ? "true" : "false");
  j += ",\"ip\":\"" + jsonEsc(netCfg.ip) + "\"";
  j += ",\"gw\":\"" + jsonEsc(netCfg.gw) + "\"";
  j += ",\"mask\":\"" + jsonEsc(netCfg.mask) + "\"";
  j += ",\"dns\":\"" + jsonEsc(netCfg.dns) + "\"";
  j += ",\"mqtt_enabled\":" + String(netCfg.mqttEnabled ? "true" : "false");
  j += ",\"mqtt_host\":\"" + jsonEsc(netCfg.mqttHost) + "\"";
  j += ",\"mqtt_port\":" + String(netCfg.mqttPort);
  j += ",\"mqtt_user\":\"" + jsonEsc(netCfg.mqttUser) + "\"";
  j += ",\"mqtt_pass_set\":" + String(netCfg.mqttPass.length() ? "true" : "false");
  j += ",\"mqtt_prefix\":\"" + jsonEsc(netCfg.mqttPrefix) + "\"";
  j += ",\"mqtt_interval\":" + String(netCfg.mqttInterval);
  j += ",\"token_set\":" + String(t.length() ? "true" : "false");
  j += ",\"net_mode\":\"" + String(netModeStr()) + "\"";
  j += ",\"current_ip\":\"" + netIp() + "\"";
  j += ",\"mqtt_state\":\"" + String(mqttStateStr()) + "\"";
  j += "}";
  sendJson(200, j);
}

void handleNetCfgSet() {
  if (!authorized()) return;
  NetConfig c = netCfg;

  // ---- Wi-Fi client ----
  String ssid = argTrim("wifi_ssid");
  String pass = server.arg("wifi_pass");
  if (ssid.length() > 32) { sendError(400, "SSID too long (max 32)"); return; }
  if (ssid.length() == 0) pass = "";                                   // hotspot only
  else if (ssid == netCfg.wifiSsid && pass.length() == 0) pass = netCfg.wifiPass;  // keep
  if (pass.length() && (pass.length() < 8 || pass.length() > 63)) {
    sendError(400, "Wi-Fi password must be 8-63 characters");
    return;
  }
  c.wifiSsid = ssid;
  c.wifiPass = pass;

  // ---- Static IP ----
  c.ip   = argTrim("ip");
  c.gw   = argTrim("gw");
  c.mask = argTrim("mask");
  c.dns  = argTrim("dns");
  if (c.ip.length()   && !validIp(c.ip))   { sendError(400, "Invalid static IP");   return; }
  if (c.gw.length()   && !validIp(c.gw))   { sendError(400, "Invalid gateway");     return; }
  if (c.mask.length() && !validIp(c.mask)) { sendError(400, "Invalid subnet mask"); return; }
  if (c.dns.length()  && !validIp(c.dns))  { sendError(400, "Invalid DNS");         return; }
  if (c.ip.length() && c.gw.length() == 0) { sendError(400, "Static IP needs a gateway"); return; }

  // ---- MQTT ----
  c.mqttEnabled = (server.arg("mqtt_enabled") == "1");
  c.mqttHost    = argTrim("mqtt_host");
  c.mqttPort    = server.arg("mqtt_port").toInt();
  c.mqttInterval = server.arg("mqtt_interval").toInt();
  if (c.mqttPort < 1 || c.mqttPort > 65535) { sendError(400, "MQTT port must be 1-65535"); return; }
  if (c.mqttInterval < 1 || c.mqttInterval > 86400) { sendError(400, "Interval must be 1-86400 s"); return; }

  String user = argTrim("mqtt_user");
  String mpass = server.arg("mqtt_pass");
  if (user.length() == 0) mpass = "";
  else if (user == netCfg.mqttUser && mpass.length() == 0) mpass = netCfg.mqttPass;  // keep
  c.mqttUser = user;
  c.mqttPass = mpass;

  String prefix = argTrim("mqtt_prefix");
  while (prefix.startsWith("/")) prefix.remove(0, 1);
  while (prefix.endsWith("/"))   prefix.remove(prefix.length() - 1);
  if (prefix.length() == 0) prefix = DEFAULT_MQTT_PREFIX;
  if (prefix.length() > 48 || prefix.indexOf('#') >= 0 || prefix.indexOf('+') >= 0) {
    sendError(400, "Invalid topic prefix");
    return;
  }
  c.mqttPrefix = prefix;

  if (c.mqttEnabled && c.mqttHost.length() == 0) { sendError(400, "MQTT host is required"); return; }

  netCfg = c;
  saveNetConfig();
  sendJson(200, "{\"ok\":true,\"restarting\":true}");
  delay(500);
  ESP.restart();
}

void setupRoutes() {
  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/config", []() {
    if (!authorized()) return;
    server.send_P(200, "text/html", CONFIG_PAGE);
  });
  server.on("/api", []() { sendJson(200, stateJson()); });
  server.on("/api/state", []() { sendJson(200, stateJson()); });
  server.on("/api/health", []() { sendJson(200, "{" + healthFields() + "}"); });
  server.on("/api/sensor", []() {
    Sensor* s = findSensor(server.arg("id"));
    if (!s) sendError(404, "unknown sensor");
    else sendJson(200, sensorJson(s));
  });
  server.on("/api/set", handleSet);
  server.on("/api/restart", handleRestart);
  server.on("/api/netconfig", HTTP_GET, handleNetCfgGet);
  server.on("/api/netconfig", HTTP_POST, handleNetCfgSet);
  server.onNotFound([]() { sendError(404, "not found"); });
  server.begin();
}

// ============================================================
//  Health / watchdog
// ============================================================
bool systemHealthy() {
  if (ESP.getFreeHeap() < MIN_FREE_HEAP) return false;   // leak / fragmentation
  if (WiFi.getMode() == WIFI_MODE_NULL) return false;    // Wi-Fi got turned off
  return true;
}

void maintainSensors() {
  for (int i = 0; i < sensorN; i++) {
    Sensor* s = sensors[i];
    uint32_t silent = s->silentFor();

    if (silent > RECOVER_MS && millis() - s->lastRecover > RECOVER_MS) {
      s->lastRecover = millis();
      s->recover();
    }
    if (s->rebootIfSilentMs && silent > s->rebootIfSilentMs) ESP.restart();
  }
}

void heartbeatLed() {
  if (STATUS_LED_PIN < 0) return;
  digitalWrite(STATUS_LED_PIN, (millis() % 3000) < 80 ? HIGH : LOW);
}

// ============================================================
//  setup / loop
// ============================================================
void setup() {
  Serial.begin(115200);

  // Task watchdog: reboot if loop() stalls
  esp_task_wdt_config_t wdt_cfg = {
    .timeout_ms     = WDT_TIMEOUT_MS,
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic  = true
  };
  if (esp_task_wdt_reconfigure(&wdt_cfg) != ESP_OK) esp_task_wdt_init(&wdt_cfg);
  esp_task_wdt_add(NULL);

  if (STATUS_LED_PIN >= 0) pinMode(STATUS_LED_PIN, OUTPUT);

  prefs.begin("station", false);
  bootCount = prefs.getInt("boots", 0) + 1;
  prefs.putInt("boots", bootCount);

  // Sensors
  registerSensors();
  for (int i = 0; i < sensorN; i++) {
    loadSettings(sensors[i]);
    sensors[i]->begin();
    sensors[i]->startedAt = millis();
  }

  // Network (hotspot or Wi-Fi client), MQTT, web server
  loadNetConfig();
  netBegin();
  mqttBegin();
  setupRoutes();

  Serial.print("Mode: ");
  Serial.print(netModeStr());
  Serial.print("  IP: ");
  Serial.println(netIp());
}

void loop() {
  for (int i = 0; i < sensorN; i++) sensors[i]->update();
  server.handleClient();
  netLoop();
  mqttLoop();
  maintainSensors();
  heartbeatLed();

  if (DAILY_RESTART_MS && millis() > DAILY_RESTART_MS) ESP.restart();

  // Feed the watchdog only if the system is healthy
  if (systemHealthy()) esp_task_wdt_reset();
}
