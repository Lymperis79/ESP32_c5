#ifndef ESP32C5_SENSOR_H
#define ESP32C5_SENSOR_H
#include <Arduino.h>
#include <math.h>

// ============================================================
//  Sensor base class
//  A driver only has to:
//    1. declare its measurements/settings in the constructor
//    2. implement update()  (NON-blocking, called every loop)
//    3. call publish(i, value) and touch() when it has new data
// ============================================================

#define MAX_SENSORS       12
#define MAX_MEASUREMENTS  8
#define MAX_SETTINGS      4

struct Measurement {
  const char* key;
  const char* unit;
  float       value;      // NAN = no value yet
  uint8_t     decimals;
};

struct Setting {
  const char* key;
  int         value;
  int         defaultValue;
};

class Sensor {
public:
  const char* id;         // unique, letters/digits/_ only (used in URLs and NVS keys)
  const char* type;       // driver name, e.g. "tfmini_plus"
  const char* location;   // free text shown on the dashboard

  uint32_t staleMs          = 3000;  // no data for this long -> ok() == false
  uint32_t rebootIfSilentMs = 0;     // 0 = never reboot because of this sensor

  Measurement meas[MAX_MEASUREMENTS];
  uint8_t     measN = 0;
  Setting     sets[MAX_SETTINGS];
  uint8_t     setN = 0;

  uint32_t lastUpdate  = 0;
  uint32_t startedAt   = 0;
  uint32_t lastRecover = 0;
  bool     hasData     = false;

  Sensor(const char* id_, const char* type_, const char* location_ = "")
    : id(id_), type(type_), location(location_) {}
  virtual ~Sensor() {}

  // ---- to implement in drivers ----
  virtual void begin() {}                 // init hardware
  virtual void update() = 0;              // read, non-blocking
  virtual void recover() {}               // called when sensor is silent (restart UART, re-init...)
  virtual bool settingsValid() { return true; }  // validate sensets after a change

  // ---- helpers for drivers ----
  int addMeasurement(const char* key, const char* unit, uint8_t decimals = 1) {
    if (measN >= MAX_MEASUREMENTS) return MAX_MEASUREMENTS - 1;
    meas[measN] = { key, unit, NAN, decimals };
    return measN++;
  }
  int addSetting(const char* key, int defaultValue) {
    if (setN >= MAX_SETTINGS) return MAX_SETTINGS - 1;
    sets[setN] = { key, defaultValue, defaultValue };
    return setN++;
  }
  void publish(int i, float v) { meas[i].value = v; }
  void touch() { lastUpdate = millis(); hasData = true; }

  // ---- used by the framework ----
  bool ok() const { return hasData && (millis() - lastUpdate < staleMs); }
  uint32_t silentFor() const { return millis() - (hasData ? lastUpdate : startedAt); }
};

// ---- Registry ----
inline Sensor* sensors[MAX_SENSORS];
inline int     sensorN = 0;

inline void addSensor(Sensor* s) {
  if (sensorN < MAX_SENSORS) sensors[sensorN++] = s;
}

inline Sensor* findSensor(const String& id) {
  for (int i = 0; i < sensorN; i++)
    if (id == sensors[i]->id) return sensors[i];
  return nullptr;
}

#endif  // ESP32C5_SENSOR_H
