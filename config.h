#ifndef ESP32C5_CONFIG_H
#define ESP32C5_CONFIG_H
// ============================================================
//  ESP32-C5 Sensor Framework - global configuration
//  Wi-Fi client and MQTT values below are only DEFAULTS.
//  The user normally sets them from the web page  http://<ip>/config
//  (saved in flash, they override these defaults).
// ============================================================

// ---- Device identity (also the mDNS name: <DEVICE_NAME>.local) ----
#define DEVICE_NAME   "silo-01"          // letters, digits, '-' only
#define FW_VERSION    "1.1.0"

// ---- Own hotspot (used when no Wi-Fi network is configured, and as fallback) ----
#define AP_SSID         "SILO-01"
#define AP_PASS         "silo12345"      // min 8 chars - CHANGE IT
#define AP_CHANNEL      6
#define AP_MAX_CLIENTS  4

// ---- Web / API security ----
// If not empty, /api/set, /api/restart and /config need ?token=<ADMIN_TOKEN>
// Strongly recommended when the board joins a shared network.
#define ADMIN_TOKEN     ""

// ---- Optional modules ----
#define ENABLE_MQTT     1                // 0 = no MQTT, PubSubClient library not needed

// ---- Defaults for first boot (before anything is saved from /config) ----
#define DEFAULT_WIFI_SSID    ""          // empty = run as own hotspot
#define DEFAULT_WIFI_PASS    ""
#define DEFAULT_MQTT_ENABLED false
#define DEFAULT_MQTT_HOST    ""
#define DEFAULT_MQTT_PORT    1883
#define DEFAULT_MQTT_USER    ""
#define DEFAULT_MQTT_PASS    ""
#define DEFAULT_MQTT_PREFIX  "station"   // topics: <prefix>/<DEVICE_NAME>/...
#define DEFAULT_MQTT_INTERVAL 10         // seconds between publishes

// ---- Wi-Fi behaviour ----
constexpr bool     USE_2G_ONLY           = true;    // true = 2.4 GHz only (hotspot visible to all phones)
constexpr uint32_t STA_CONNECT_TIMEOUT_MS = 20000;  // boot: give up on the network after this
constexpr uint32_t STA_LOST_AP_MS         = 60000;  // network lost this long -> hotspot comes back
constexpr uint32_t STA_RETRY_MS           = 120000; // while in hotspot fallback, retry network this often
constexpr uint32_t AP_GRACE_MS            = 60000;  // network is back this long -> hotspot is shut down

// ---- Status LED (-1 = disabled). Short flash every 3 s = alive ----
#define STATUS_LED_PIN  -1

// ---- Reliability ----
constexpr uint32_t WDT_TIMEOUT_MS   = 10000;                   // reboot if loop() stalls
constexpr uint32_t MIN_FREE_HEAP    = 20000;                   // bytes, below = unhealthy
constexpr uint32_t RECOVER_MS       = 15000;                   // sensor silent -> recover()
constexpr uint32_t DAILY_RESTART_MS = 24UL * 3600UL * 1000UL;  // 0 = disabled

#endif  // ESP32C5_CONFIG_H
