#ifndef ESP32C5_SENSOR_TFMINI_H
#define ESP32C5_SENSOR_TFMINI_H
#include "sensor.h"

// ============================================================
//  Benewake TFMini Plus (UART 115200)
//  Measurements: distance (cm), level (%), strength, temp (C)
//  Settings    : empty_cm, full_cm   (silo calibration)
//  Frame: 59 59 DistL DistH StrL StrH TempL TempH Checksum
// ============================================================
class TFMiniPlus : public Sensor {
  HardwareSerial& port;
  int rxPin, txPin;
  int iDist, iLevel, iStr, iTemp;

  uint8_t f[9];
  int     idx  = 0;
  int     buf[5];
  int     bufN = 0;

  int median5() {
    int t[5];
    for (int i = 0; i < bufN; i++) t[i] = buf[i];
    for (int i = 0; i < bufN; i++)
      for (int j = i + 1; j < bufN; j++)
        if (t[j] < t[i]) { int x = t[i]; t[i] = t[j]; t[j] = x; }
    return t[bufN / 2];
  }

public:
  TFMiniPlus(const char* id, HardwareSerial& p, int rx, int tx, const char* location = "")
    : Sensor(id, "tfmini_plus", location), port(p), rxPin(rx), txPin(tx) {
    iDist  = addMeasurement("distance", "cm", 0);
    iLevel = addMeasurement("level", "%", 0);
    iStr   = addMeasurement("strength", "", 0);
    iTemp  = addMeasurement("temp", "C", 1);
    addSetting("empty_cm", 500);   // sensor -> material when silo is EMPTY
    addSetting("full_cm", 30);     // sensor -> material when silo is FULL
    staleMs = 2000;
    rebootIfSilentMs = 600000UL;   // 10 min without data -> reboot
  }

  void begin() override { port.begin(115200, SERIAL_8N1, rxPin, txPin); }

  void recover() override {
    port.end();
    port.begin(115200, SERIAL_8N1, rxPin, txPin);
  }

  bool settingsValid() override { return sets[0].value > sets[1].value && sets[1].value >= 0; }

  void update() override {
    while (port.available()) {
      uint8_t b = port.read();
      if (idx == 0 && b != 0x59) continue;
      if (idx == 1 && b != 0x59) { idx = 0; continue; }
      f[idx++] = b;
      if (idx < 9) continue;
      idx = 0;

      uint8_t sum = 0;
      for (int i = 0; i < 8; i++) sum += f[i];
      if (sum != f[8]) continue;

      int d = f[2] | (f[3] << 8);
      int s = f[4] | (f[5] << 8);
      if (s < 100 || s == 65535 || d <= 0) continue;   // weak / invalid

      if (bufN < 5) buf[bufN++] = d;
      else { for (int i = 0; i < 4; i++) buf[i] = buf[i + 1]; buf[4] = d; }
      int dist = median5();

      int e = sets[0].value, fl = sets[1].value;
      float pct = (e != fl) ? 100.0f * (e - dist) / (float)(e - fl) : 0;
      pct = constrain(pct, 0.0f, 100.0f);

      publish(iDist, dist);
      publish(iLevel, pct);
      publish(iStr, s);
      publish(iTemp, (f[6] | (f[7] << 8)) / 8.0f - 256);
      touch();
    }
  }
};

#endif  // ESP32C5_SENSOR_TFMINI_H
