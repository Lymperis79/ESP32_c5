#ifndef ESP32C5_SENSOR_DIGITAL_H
#define ESP32C5_SENSOR_DIGITAL_H
#include "sensor.h"

// ============================================================
//  Digital input (float switch, door contact, PIR, button...)
//  Measurement: state (1 = active, 0 = inactive)
//  activeLow = true -> uses INPUT_PULLUP, LOW means active
// ============================================================
class DigitalInput : public Sensor {
  uint8_t  pin;
  bool     activeLow;
  int      iState;
  uint32_t last = 0;

public:
  DigitalInput(const char* id, uint8_t pin_, bool activeLow_ = false, const char* location = "")
    : Sensor(id, "digital_input", location), pin(pin_), activeLow(activeLow_) {
    iState = addMeasurement("state", "", 0);
    staleMs = 2000;
  }

  void begin() override { pinMode(pin, activeLow ? INPUT_PULLUP : INPUT); }

  void update() override {
    if (millis() - last < 50) return;       // 50 ms poll = simple debounce
    last = millis();
    bool v = digitalRead(pin);
    if (activeLow) v = !v;
    publish(iState, v ? 1 : 0);
    touch();
  }
};

#endif  // ESP32C5_SENSOR_DIGITAL_H
