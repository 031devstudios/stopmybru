#include <WiFi.h>
#include <LittleFS.h>
#include "config.h"
#include "RelayController.h"
#include "EspNowComms.h"
#include "WiFiManager.h"
#include "WebServer.h"

// ============================================================
// Global objects
// ============================================================
RelayController relayController(RELAY_GPIO, STATUS_LED_GPIO);
EspNowComms     espNowComms(&relayController);

// ============================================================
void setup() {
    Serial.begin(115200);
    setCpuFrequencyMhz(80);

    Serial.println("=================================");
    Serial.println("StopMyBru v1.0.0");
    Serial.println("Weight-triggered relay module");
    Serial.println("Board: Seeed XIAO ESP32-S3");
    Serial.println("=================================");

    // ---- Filesystem ------------------------------------------
    if (!LittleFS.begin(/*formatOnFail=*/true)) {
        Serial.println("WARNING: LittleFS mount failed — web UI unavailable");
        Serial.println("Run: pio run -t uploadfs");
    } else {
        Serial.println("LittleFS mounted");
    }

    // ---- Relay controller: configure GPIO, load NVS settings --
    relayController.begin();

    // ---- WiFi: start AP on channel 1 -------------------------
    // EspNowComms will change the channel after pairing if needed
    setupWiFi(1);

    // ---- ESP-NOW: init + restore or start pairing scan --------
    // Must come AFTER WiFi is initialised
    espNowComms.begin();

    // ---- Web server: async HTTP on port 80 -------------------
    setupWebServer(relayController, espNowComms);
    startWebServer();

    Serial.println("=================================");
    Serial.printf("AP:  %s\n", getApSSID().c_str());
    Serial.printf("IP:  %s\n", getApIP().toString().c_str());
    Serial.printf("URL: http://stopmybru.local  or  http://%s\n",
                  getApIP().toString().c_str());
    Serial.println("=================================");
    Serial.println("StopMyBru ready");
}

// ============================================================
void loop() {
    // Drive the ESP-NOW pairing state machine and send periodic
    // STATUS_ACK heartbeats to WMB
    espNowComms.update();

    // Safety check: turn relay OFF if WMB weight updates stop
    // arriving while the relay is energised (e.g. WMB rebooted)
    relayController.checkTimeout();

    delay(10);  // Cooperative yield — async web server runs here
}
