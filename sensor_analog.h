#ifndef ESP32C5_SENSOR_ANALOG_H
#define ESP32C5_SENSOR_ANALOG_H
#include "sensor.h"

// ============================================================
//  Analog input (LDR, battery divider, 4-20mA shunt, pot...)
//  Measurements: raw (ADC counts), millivolts (calibrated by ESP32)
//  Averages 8 samples every 200 ms.
//  NOTE: check which GPIOs of your board are ADC-capable.
// ============================================================
class AnalogInput : public Sensor {
  uint8_t  pin;
  int      iRaw, iMv;
  uint32_t last = 0;

public:
  AnalogInput(const char* id, uint8_t pin_, const char* location = "")
    : Sensor(id, "analog_input", location), pin(pin_) {
    iRaw = addMeasurement("raw", "", 0);
    iMv  = addMeasurement("millivolts", "mV", 0);
    staleMs = 2000;
  }

  void begin() override { pinMode(pin, INPUT); }

  void update() override {
    if (millis() - last < 200) return;
    last = millis();
    uint32_t raw = 0, mv = 0;
    for (int i = 0; i < 8; i++) {
      raw += analogRead(pin);
      mv  += analogReadMilliVolts(pin);
    }
    publish(iRaw, raw / 8.0f);
    publish(iMv, mv / 8.0f);
    touch();
  }
};

#endif  // ESP32C5_SENSOR_ANALOG_H
