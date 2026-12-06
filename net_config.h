#ifndef ESP32C5_NET_CONFIG_H
#define ESP32C5_NET_CONFIG_H
#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

// ============================================================
//  Runtime network + MQTT configuration, saved in flash (NVS).
//  Edited from the web page /config, defaults come from config.h
// ============================================================
struct NetConfig {
  // Wi-Fi client. Empty SSID = no client, board is its own hotspot.
  String wifiSsid;
  String wifiPass;
  // Static IP (optional). Empty ip = DHCP.
  String ip, gw, mask, dns;
  // MQTT
  bool   mqttEnabled  = false;
  String mqttHost;
  int    mqttPort     = 1883;
  String mqttUser, mqttPass;
  String mqttPrefix;
  int    mqttInterval = 10;
};

inline NetConfig netCfg;

inline void loadNetConfig() {
  Preferences p;
  p.begin("netcfg", false);
  netCfg.wifiSsid     = p.getString("w_ssid", DEFAULT_WIFI_SSID);
  netCfg.wifiPass     = p.getString("w_pass", DEFAULT_WIFI_PASS);
  netCfg.ip           = p.getString("ip", "");
  netCfg.gw           = p.getString("gw", "");
  netCfg.mask         = p.getString("mask", "");
  netCfg.dns          = p.getString("dns", "");
  netCfg.mqttEnabled  = p.getBool("m_en", DEFAULT_MQTT_ENABLED);
  netCfg.mqttHost     = p.getString("m_host", DEFAULT_MQTT_HOST);
  netCfg.mqttPort     = p.getInt("m_port", DEFAULT_MQTT_PORT);
  netCfg.mqttUser     = p.getString("m_user", DEFAULT_MQTT_USER);
  netCfg.mqttPass     = p.getString("m_pass", DEFAULT_MQTT_PASS);
  netCfg.mqttPrefix   = p.getString("m_pref", DEFAULT_MQTT_PREFIX);
  netCfg.mqttInterval = p.getInt("m_int", DEFAULT_MQTT_INTERVAL);
  p.end();
}

inline void saveNetConfig() {
  Preferences p;
  p.begin("netcfg", false);
  p.putString("w_ssid", netCfg.wifiSsid);
  p.putString("w_pass", netCfg.wifiPass);
  p.putString("ip", netCfg.ip);
  p.putString("gw", netCfg.gw);
  p.putString("mask", netCfg.mask);
  p.putString("dns", netCfg.dns);
  p.putBool("m_en", netCfg.mqttEnabled);
  p.putString("m_host", netCfg.mqttHost);
  p.putInt("m_port", netCfg.mqttPort);
  p.putString("m_user", netCfg.mqttUser);
  p.putString("m_pass", netCfg.mqttPass);
  p.putString("m_pref", netCfg.mqttPrefix);
  p.putInt("m_int", netCfg.mqttInterval);
  p.end();
}

#endif  // ESP32C5_NET_CONFIG_H
