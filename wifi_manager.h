#ifndef ESP32C5_WIFI_MANAGER_H
#define ESP32C5_WIFI_MANAGER_H
#include <WiFi.h>
#include <ESPmDNS.h>
#include "config.h"
#include "net_config.h"

// ============================================================
//  Wi-Fi manager
//
//  No SSID configured  -> NET_AP_ONLY      own hotspot 192.168.4.1 (DHCP server on)
//  SSID configured     -> NET_STA_CONNECTING -> NET_STA
//                         client only, hotspot OFF, IP from the router (or static)
//  Network not reachable (boot timeout, or lost for STA_LOST_AP_MS)
//                      -> NET_AP_FALLBACK  hotspot back ON + periodic retry.
//                         When the network returns, the hotspot is shut down
//                         again after AP_GRACE_MS.
//  So you can never lock yourself out with a wrong password.
// ============================================================

enum NetState : uint8_t { NET_AP_ONLY, NET_STA_CONNECTING, NET_STA, NET_AP_FALLBACK };

inline NetState netState      = NET_AP_ONLY;
inline uint32_t netStateSince = 0;
inline uint32_t staLostSince  = 0;
inline uint32_t staUpSince    = 0;
inline uint32_t nextStaTry    = 0;
inline bool     mdnsOn        = false;

inline bool staConfigured() { return netCfg.wifiSsid.length() > 0; }

inline void netApplyBand() {
  if (USE_2G_ONLY) WiFi.setBandMode(WIFI_BAND_MODE_2G_ONLY);
}

inline void netStartAP() {
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, 0, AP_MAX_CLIENTS);
}

inline void netApplyStaticIp() {
  IPAddress ip, gw, mask, dns;
  if (netCfg.ip.length() == 0 || !ip.fromString(netCfg.ip)) return;   // DHCP
  if (!gw.fromString(netCfg.gw))     gw   = IPAddress(0, 0, 0, 0);
  if (!mask.fromString(netCfg.mask)) mask = IPAddress(255, 255, 255, 0);
  if (!dns.fromString(netCfg.dns))   dns  = gw;
  WiFi.config(ip, gw, mask, dns);
}

inline void netStartSta() {
  netApplyStaticIp();
  WiFi.begin(netCfg.wifiSsid.c_str(), netCfg.wifiPass.c_str());
}

inline void netSetState(NetState s) {
  netState = s;
  netStateSince = millis();
  if (mdnsOn) { MDNS.end(); mdnsOn = false; }
}

inline void netBegin() {
  WiFi.persistent(false);
  WiFi.setHostname(DEVICE_NAME);
  if (staConfigured()) {
    WiFi.mode(WIFI_STA);
    netApplyBand();
    WiFi.setAutoReconnect(true);
    netStartSta();
    netSetState(NET_STA_CONNECTING);
  } else {
    WiFi.mode(WIFI_AP);
    netApplyBand();
    netStartAP();
    netSetState(NET_AP_ONLY);
  }
}

inline void netEnterFallback() {
  WiFi.setAutoReconnect(false);          // retry only every STA_RETRY_MS (scanning disturbs the hotspot)
  WiFi.mode(WIFI_AP_STA);
  netApplyBand();
  netStartAP();
  nextStaTry  = millis() + STA_RETRY_MS;
  staLostSince = 0;
  staUpSince   = 0;
  netSetState(NET_AP_FALLBACK);
}

inline void netLoop() {
  bool up = (WiFi.status() == WL_CONNECTED);

  switch (netState) {
    case NET_STA_CONNECTING:
      if (up) { staLostSince = 0; netSetState(NET_STA); }
      else if (millis() - netStateSince > STA_CONNECT_TIMEOUT_MS) netEnterFallback();
      break;

    case NET_STA:
      if (up) staLostSince = 0;
      else if (!staLostSince) staLostSince = millis();
      else if (millis() - staLostSince > STA_LOST_AP_MS) netEnterFallback();
      break;

    case NET_AP_FALLBACK:
      if (up) {
        if (!staUpSince) staUpSince = millis();
        else if (millis() - staUpSince > AP_GRACE_MS) {      // network is stable -> hotspot off
          WiFi.softAPdisconnect(true);
          WiFi.mode(WIFI_STA);
          netApplyBand();
          WiFi.setAutoReconnect(true);
          netSetState(NET_STA);
        }
      } else {
        staUpSince = 0;
        if ((int32_t)(millis() - nextStaTry) >= 0) {
          nextStaTry = millis() + STA_RETRY_MS;
          netStartSta();
        }
      }
      break;

    default: break;
  }

  // mDNS: reach the board as http://<DEVICE_NAME>.local when on a network
  if (!mdnsOn && up) {
    mdnsOn = MDNS.begin(DEVICE_NAME);
    if (mdnsOn) MDNS.addService("http", "tcp", 80);
  }
}

// ---- info helpers ----
inline const char* netModeStr() {
  switch (netState) {
    case NET_AP_ONLY:        return "ap";
    case NET_STA_CONNECTING: return "connecting";
    case NET_STA:            return WiFi.status() == WL_CONNECTED ? "sta" : "sta_lost";
    default:                 return "ap_fallback";
  }
}

inline String netIp() {
  if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
  if (WiFi.getMode() & WIFI_MODE_AP) return WiFi.softAPIP().toString();
  return String("0.0.0.0");
}

inline bool netApActive() { return (WiFi.getMode() & WIFI_MODE_AP) != 0; }

#endif  // ESP32C5_WIFI_MANAGER_H
