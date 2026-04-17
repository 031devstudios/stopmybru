#include "WebServer.h"
#include "RelayController.h"
#include "EspNowComms.h"
#include "WiFiManager.h"
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>

static AsyncWebServer server(80);
static RelayController* _relay  = nullptr;
static EspNowComms*     _espNow = nullptr;

// ============================================================
// Helper — convert PairingState to a string for JSON
// ============================================================
static const char* pairingStateStr(PairingState s) {
    switch (s) {
        case PairingState::SCANNING:         return "scanning";
        case PairingState::AWAITING_CONFIRM: return "pairing";
        case PairingState::PAIRED:           return "paired";
        default:                             return "idle";
    }
}

// ============================================================
void setupWebServer(RelayController& relay, EspNowComms& espNow) {
    _relay  = &relay;
    _espNow = &espNow;

    // ---- Static files from LittleFS --------------------------
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

    // ---- GET /api/status -------------------------------------
    // Returns the full device state as JSON
    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        const uint8_t* mac = _espNow->getWmbMac();
        char macStr[18];
        snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

        unsigned long uptimeSec = millis() / 1000;

        String json = "{";
        json += "\"paired\":"        + String(_espNow->isPaired() ? "true" : "false") + ",";
        json += "\"pairingState\":\"" + String(pairingStateStr(_espNow->getState())) + "\",";
        json += "\"wmbMac\":\""      + String(macStr) + "\",";
        json += "\"wmbChannel\":"    + String(_espNow->getWmbChannel()) + ",";
        json += "\"relayOn\":"       + String(_relay->isRelayOn()   ? "true" : "false") + ",";
        json += "\"setpoint\":"      + String(_relay->getSetpoint(), 1) + ",";
        json += "\"invert\":"        + String(_relay->isInverted()  ? "true" : "false") + ",";
        json += "\"lastWeight\":"    + String(_relay->getLastWeight(), 1) + ",";
        json += "\"weightValid\":"   + String(_relay->isWeightValid() ? "true" : "false") + ",";
        json += "\"apSSID\":\""      + getApSSID() + "\",";
        json += "\"apIP\":\""        + getApIP().toString() + "\",";
        json += "\"uptime\":"        + String(uptimeSec);
        json += "}";

        request->send(200, "application/json", json);
    });

    // ---- POST /api/relay/on ----------------------------------
    server.on("/api/relay/on", HTTP_POST, [](AsyncWebServerRequest* request) {
        _relay->setRelay(true);
        request->send(200, "application/json", "{\"ok\":true,\"relay\":true}");
    });

    // ---- POST /api/relay/off ---------------------------------
    server.on("/api/relay/off", HTTP_POST, [](AsyncWebServerRequest* request) {
        _relay->setRelay(false);
        request->send(200, "application/json", "{\"ok\":true,\"relay\":false}");
    });

    // ---- POST /api/unpair ------------------------------------
    server.on("/api/unpair", HTTP_POST, [](AsyncWebServerRequest* request) {
        _espNow->unpair();
        request->send(200, "application/json", "{\"ok\":true}");
    });

    // ---- POST /api/restart -----------------------------------
    server.on("/api/restart", HTTP_POST, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json", "{\"ok\":true}");
        delay(300);
        ESP.restart();
    });

    // ---- 404 fallback ----------------------------------------
    server.onNotFound([](AsyncWebServerRequest* request) {
        if (request->url().startsWith("/api/")) {
            request->send(404, "application/json", "{\"error\":\"Not found\"}");
        } else {
            request->send(LittleFS, "/index.html", "text/html");
        }
    });
}

// ============================================================
void startWebServer() {
    server.begin();
    Serial.printf("WebServer: http://%s  (http://" MDNS_HOSTNAME ".local)\n",
                  getApIP().toString().c_str());
}
