#pragma once
#include <Arduino.h>
#include <IPAddress.h>

// ============================================================
// WiFiManager (SMB) — Starts the ESP32 in AP mode and provides
// helpers for channel management used by EspNowComms.
//
// The AP SSID is "StopMyBru-XXXX" where XXXX is the last two
// bytes of the WiFi MAC address (makes every unit unique).
//
// mDNS is registered as "stopmybru.local" for browsers that
// support it; otherwise clients use 192.168.4.1.
// ============================================================

// Start AP mode on the given channel (call once in setup)
void     setupWiFi(uint8_t channel = 1);

// Change the operating channel without restarting the AP;
// called by EspNowComms after pairing to lock onto WMB's channel
void     setWiFiChannel(uint8_t channel);

// Getters used by EspNowComms and WebServer
String   getApSSID();
IPAddress getApIP();
uint8_t  getCurrentChannel();
