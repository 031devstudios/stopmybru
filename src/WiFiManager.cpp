#include "WiFiManager.h"
#include "config.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include "esp_wifi.h"

static String   _apSSID;
static uint8_t  _currentChannel = 1;

// ============================================================
void setupWiFi(uint8_t channel) {
    _currentChannel = channel;

    // Build unique SSID from the last two MAC bytes
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char ssid[32];
    snprintf(ssid, sizeof(ssid), "StopMyBru-%02X%02X", mac[4], mac[5]);
    _apSSID = String(ssid);

    WiFi.mode(WIFI_AP);
    WiFi.softAP(_apSSID.c_str(), AP_PASSWORD, channel);

    Serial.printf("WiFi AP: SSID=%s  IP=%s  ch=%d\n",
                  _apSSID.c_str(),
                  WiFi.softAPIP().toString().c_str(),
                  channel);

    // mDNS — clients on the AP can reach http://stopmybru.local
    if (MDNS.begin(MDNS_HOSTNAME)) {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("mDNS: http://%s.local\n", MDNS_HOSTNAME);
    }
}

// ============================================================
void setWiFiChannel(uint8_t channel) {
    if (channel == _currentChannel) return;
    _currentChannel = channel;
    // esp_wifi_set_channel is fast (no AP restart needed)
    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
    Serial.printf("WiFi: channel → %d\n", channel);
}

// ============================================================
String   getApSSID()          { return _apSSID; }
IPAddress getApIP()           { return WiFi.softAPIP(); }
uint8_t  getCurrentChannel()  { return _currentChannel; }
