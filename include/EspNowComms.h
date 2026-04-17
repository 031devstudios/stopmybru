#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include "espnow_protocol.h"
#include "config.h"

class RelayController;  // Forward declaration

// ============================================================
// PairingState — FSM states for the ESP-NOW pairing process
// ============================================================
enum class PairingState : uint8_t {
    IDLE,              // Nothing happening
    SCANNING,          // Channel-hopping looking for a PAIRING_BEACON
    AWAITING_CONFIRM,  // Sent PAIRING_RESPONSE, waiting for CONFIRM
    PAIRED             // Active pairing with WMB; normal operation
};

// ============================================================
// EspNowComms — ESP-NOW communication layer for StopMyBru
//
// On boot:
//   - If a WMB MAC is stored in NVS → jump straight to PAIRED
//   - Otherwise → start SCANNING (channel 1-13 @ 200 ms/ch)
//
// Pairing handshake:
//   WMB broadcasts PAIRING_BEACON  → SMB sends PAIRING_RESPONSE
//   WMB replies with PAIRING_CONFIRM → SMB transitions to PAIRED
//
// Normal operation (PAIRED):
//   Receives: RELAY_ON, RELAY_OFF, WEIGHT_UPDATE, CONFIG_UPDATE
//   Sends:    STATUS_ACK every STATUS_ACK_INTERVAL_MS
//
// Thread-safety note:
//   handleRecv() runs in the WiFi driver task (core 0).
//   Main loop runs on core 1.  Relay GPIO writes are atomic
//   for our use case; a mutex is not added to keep code lean.
//   Deferred actions (channel change, STATUS_ACK) are applied
//   safely in update() on the main loop.
// ============================================================

class EspNowComms {
public:
    explicit EspNowComms(RelayController* relay);

    // Call once in setup() — after WiFi is initialised
    void begin();

    // Drive the state machine — call every loop() iteration
    void update();

    // Kick off a fresh 30-second pairing scan (SCANNING state)
    void startPairingScan();

    // Clear stored pairing and restart scan
    void unpair();

    // ---- Accessors used by WebServer ----
    bool         isPaired()       const { return _state == PairingState::PAIRED; }
    PairingState getState()       const { return _state; }
    const uint8_t* getWmbMac()   const { return _wmbMac; }
    uint8_t      getWmbChannel() const { return _wmbChannel; }

    // Immediately send a STATUS_ACK to WMB (safe to call from loop)
    void sendStatusAck();

    // ---- NVS ----
    void loadFromNVS();
    void saveToNVS();

private:
    RelayController* _relay;

    PairingState  _state           = PairingState::IDLE;
    uint8_t       _wmbMac[6]      = {0};
    uint8_t       _wmbChannel     = 1;
    bool          _hasPairedMac   = false;
    bool          _peerRegistered = false;

    // Channel scanning
    uint8_t       _scanChannel      = CHANNEL_SCAN_MIN;
    unsigned long _scanChannelStart = 0;
    unsigned long _pairingStartTime = 0;

    // AWAITING_CONFIRM state
    uint8_t       _pendingMac[6]     = {0};
    unsigned long _awaitConfirmStart = 0;

    // Deferred actions (set in callback, applied in update())
    volatile bool    _channelChangePending = false;
    volatile uint8_t _pendingChannel       = 0;
    volatile bool    _sendAckPending       = false;

    // Periodic STATUS_ACK
    unsigned long _lastStatusAck = 0;

    // Static singleton for the C-style callback
    static EspNowComms* _instance;

    // ESP-NOW receive callback (runs in WiFi driver task)
    // Uses old-style signature compatible with Arduino-ESP32 3.x (espressif32@6.x)
    static void onReceive(const uint8_t* mac, const uint8_t* data, int len);

    void handleRecv(const uint8_t* mac, const uint8_t* data, int len);

    // Peer management helpers
    bool registerPeer(const uint8_t* mac);
    void removePeer(const uint8_t* mac);

    // Change WiFi operating channel (calls WiFiManager)
    void setChannel(uint8_t channel);
};
