#include "EspNowComms.h"
#include "RelayController.h"
#include "WiFiManager.h"
#include "config.h"
#include <WiFi.h>
#include <Preferences.h>
#include "esp_wifi.h"

// Static singleton pointer for the C-style ESP-NOW callback
EspNowComms* EspNowComms::_instance = nullptr;

// ============================================================
EspNowComms::EspNowComms(RelayController* relay) : _relay(relay) {
    _instance = this;
}

// ============================================================
void EspNowComms::begin() {
    loadFromNVS();

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW: init FAILED");
        return;
    }
    esp_now_register_recv_cb(EspNowComms::onReceive);
    Serial.println("ESP-NOW: Initialized");

    if (_hasPairedMac) {
        // Restore from NVS — no scanning needed
        Serial.printf("ESP-NOW: Restoring pairing (ch %d, MAC %02X:%02X:%02X:%02X:%02X:%02X)\n",
                      _wmbChannel,
                      _wmbMac[0], _wmbMac[1], _wmbMac[2],
                      _wmbMac[3], _wmbMac[4], _wmbMac[5]);
        setChannel(_wmbChannel);
        if (registerPeer(_wmbMac)) {
            _peerRegistered = true;
            _state = PairingState::PAIRED;
            Serial.println("ESP-NOW: Auto-paired (NVS restore)");
        } else {
            Serial.println("ESP-NOW: Peer registration failed — starting fresh scan");
            startPairingScan();
        }
    } else {
        Serial.println("ESP-NOW: No stored pairing — starting scan");
        startPairingScan();
    }
}

// ============================================================
void EspNowComms::update() {
    unsigned long now = millis();

    // ---- Apply deferred actions from receive callback ----
    if (_channelChangePending) {
        _channelChangePending = false;
        setChannel(_pendingChannel);
    }
    if (_sendAckPending) {
        _sendAckPending = false;
        sendStatusAck();
    }

    // ---- State machine ----
    switch (_state) {

    case PairingState::SCANNING:
        // Abort after PAIRING_TIMEOUT_MS
        if (now - _pairingStartTime >= PAIRING_TIMEOUT_MS) {
            Serial.println("ESP-NOW: Pairing scan timed out — reverting to ch 1");
            _state = PairingState::IDLE;
            setChannel(1);
            break;
        }
        // Hop to next channel every CHANNEL_SCAN_DWELL_MS
        if (now - _scanChannelStart >= CHANNEL_SCAN_DWELL_MS) {
            _scanChannel++;
            if (_scanChannel > CHANNEL_SCAN_MAX) {
                _scanChannel = CHANNEL_SCAN_MIN;
            }
            esp_wifi_set_channel(_scanChannel, WIFI_SECOND_CHAN_NONE);
            _scanChannelStart = now;
        }
        break;

    case PairingState::AWAITING_CONFIRM:
        if (now - _awaitConfirmStart >= PAIRING_CONFIRM_TIMEOUT_MS) {
            Serial.println("ESP-NOW: PAIRING_CONFIRM timeout — resuming scan");
            removePeer(_pendingMac);
            _state = PairingState::SCANNING;
            _scanChannelStart = now;
        }
        break;

    case PairingState::PAIRED:
        // Send periodic heartbeat to WMB
        if (now - _lastStatusAck >= STATUS_ACK_INTERVAL_MS) {
            sendStatusAck();
            _lastStatusAck = now;
        }
        break;

    default:
        break;
    }
}

// ============================================================
void EspNowComms::startPairingScan() {
    _state            = PairingState::SCANNING;
    _scanChannel      = CHANNEL_SCAN_MIN;
    _scanChannelStart = millis();
    _pairingStartTime = millis();
    esp_wifi_set_channel(_scanChannel, WIFI_SECOND_CHAN_NONE);
    Serial.printf("ESP-NOW: Pairing scan started (ch %d–%d, %d ms/ch, timeout %d s)\n",
                  CHANNEL_SCAN_MIN, CHANNEL_SCAN_MAX,
                  CHANNEL_SCAN_DWELL_MS,
                  PAIRING_TIMEOUT_MS / 1000);
}

// ============================================================
void EspNowComms::unpair() {
    Serial.println("ESP-NOW: Unpairing");
    if (_peerRegistered) {
        removePeer(_wmbMac);
        _peerRegistered = false;
    }
    _hasPairedMac = false;
    memset(_wmbMac, 0, 6);
    _wmbChannel = 1;

    Preferences prefs;
    if (prefs.begin(NVS_ESPNOW_NS, false)) {
        prefs.putBool("paired", false);
        prefs.end();
    }
    startPairingScan();
}

// ============================================================
void EspNowComms::sendStatusAck() {
    if (!_peerRegistered || _state != PairingState::PAIRED) return;

    PktStatusAck pkt;
    pkt.type       = PKT_STATUS_ACK;
    pkt.relayOn    = _relay->isRelayOn() ? 1 : 0;
    pkt.lastWeight = _relay->getLastWeight();
    pkt.setpoint   = _relay->getSetpoint();

    esp_now_send(_wmbMac, reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt));
}

// ============================================================
// Static ESP-NOW receive callback — runs in the WiFi driver task
// ============================================================
void EspNowComms::onReceive(const uint8_t* mac, const uint8_t* data, int len) {
    if (_instance) {
        _instance->handleRecv(mac, data, len);
    }
}

// ============================================================
void EspNowComms::handleRecv(const uint8_t* mac, const uint8_t* data, int len) {
    if (len < 1) return;

    const uint8_t pktType = data[0];

    switch (pktType) {

    // ----------------------------------------------------------
    case PKT_PAIRING_BEACON: {
        if (_state != PairingState::SCANNING && _state != PairingState::IDLE) break;
        if (len < static_cast<int>(sizeof(PktPairingBeacon))) break;

        const auto* pkt = reinterpret_cast<const PktPairingBeacon*>(data);
        Serial.printf("ESP-NOW: BEACON from %02X:%02X:%02X:%02X:%02X:%02X ch=%d\n",
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], pkt->channel);

        // Register the sender as a temporary peer so we can reply
        memcpy(_pendingMac, mac, 6);
        if (!esp_now_is_peer_exist(mac)) {
            registerPeer(mac);
        }

        // Send PAIRING_RESPONSE immediately (reply must be on the same channel)
        PktPairingResponse resp;
        resp.type = PKT_PAIRING_RESPONSE;
        WiFi.macAddress(resp.mac);

        esp_err_t err = esp_now_send(mac,
                                     reinterpret_cast<const uint8_t*>(&resp),
                                     sizeof(resp));
        if (err == ESP_OK) {
            _state             = PairingState::AWAITING_CONFIRM;
            _awaitConfirmStart = millis();
            Serial.println("ESP-NOW: PAIRING_RESPONSE sent — awaiting CONFIRM");
        } else {
            Serial.printf("ESP-NOW: PAIRING_RESPONSE send error: %s\n",
                          esp_err_to_name(err));
            removePeer(mac);
        }
        break;
    }

    // ----------------------------------------------------------
    case PKT_PAIRING_CONFIRM: {
        if (_state != PairingState::AWAITING_CONFIRM) break;
        if (len < static_cast<int>(sizeof(PktPairingConfirm))) break;

        const auto* pkt = reinterpret_cast<const PktPairingConfirm*>(data);

        // Commit the pairing
        memcpy(_wmbMac, mac, 6);
        _wmbChannel   = pkt->channel;
        _hasPairedMac = true;
        _peerRegistered = true;

        // If the beacon sender ≠ confirm sender, remove the stale entry
        if (memcmp(_pendingMac, mac, 6) != 0) {
            removePeer(_pendingMac);
        }

        saveToNVS();
        _state = PairingState::PAIRED;

        Serial.printf("ESP-NOW: PAIRED! WMB=%02X:%02X:%02X:%02X:%02X:%02X ch=%d\n",
                      _wmbMac[0], _wmbMac[1], _wmbMac[2],
                      _wmbMac[3], _wmbMac[4], _wmbMac[5],
                      _wmbChannel);

        // Defer channel lock and initial STATUS_ACK to update() (main loop)
        // to avoid calling WiFi/NVS functions from the WiFi driver task
        _pendingChannel       = _wmbChannel;
        _channelChangePending = true;
        _sendAckPending       = true;
        break;
    }

    // ----------------------------------------------------------
    case PKT_RELAY_ON:
        if (_state == PairingState::PAIRED) {
            Serial.println("ESP-NOW: RELAY_ON");
            _relay->setRelay(true);
            _sendAckPending = true;
        }
        break;

    // ----------------------------------------------------------
    case PKT_RELAY_OFF:
        if (_state == PairingState::PAIRED) {
            Serial.println("ESP-NOW: RELAY_OFF");
            _relay->setRelay(false);
            _sendAckPending = true;
        }
        break;

    // ----------------------------------------------------------
    case PKT_WEIGHT_UPDATE: {
        if (_state != PairingState::PAIRED) break;
        if (len < static_cast<int>(sizeof(PktWeightUpdate))) break;

        const auto* pkt = reinterpret_cast<const PktWeightUpdate*>(data);

        // Throttled diagnostic: log weight + relay state every 3 seconds
        static unsigned long _lastWeightLog = 0;
        unsigned long now = millis();
        if (now - _lastWeightLog >= 3000) {
            _lastWeightLog = now;
            Serial.printf("[DBG] Weight=%.1fg  relayOn=%s  setpoint=%.1fg\n",
                          pkt->weight,
                          _relay->isRelayOn() ? "YES" : "NO",
                          _relay->getSetpoint());
            if (!_relay->isRelayOn()) {
                Serial.println("[DBG] Relay is OFF — start WMB timer or press Force ON to arm");
            }
        }

        bool tripped = _relay->updateWeight(pkt->weight);
        if (tripped) {
            // Weight target reached — notify WMB immediately
            _sendAckPending = true;
        }
        break;
    }

    // ----------------------------------------------------------
    case PKT_CONFIG_UPDATE: {
        if (_state != PairingState::PAIRED) break;
        if (len < static_cast<int>(sizeof(PktConfigUpdate))) break;

        const auto* pkt = reinterpret_cast<const PktConfigUpdate*>(data);
        Serial.printf("ESP-NOW: CONFIG_UPDATE setpoint=%.1fg invert=%d ch=%d\n",
                      pkt->setpoint, pkt->invert, pkt->channel);

        _relay->setSetpoint(pkt->setpoint);
        _relay->setInvert(pkt->invert != 0);

        // Re-sync channel if WMB has moved (e.g. router changed channels)
        if (pkt->channel != _wmbChannel) {
            _wmbChannel           = pkt->channel;
            _pendingChannel       = pkt->channel;
            _channelChangePending = true;
            saveToNVS();
        }
        _sendAckPending = true;
        break;
    }

    default:
        break;
    }
}

// ============================================================
// Peer helpers
// ============================================================

bool EspNowComms::registerPeer(const uint8_t* mac) {
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, mac, 6);
    peer.channel = 0;       // 0 = use device's current operating channel
    peer.ifidx   = WIFI_IF_AP;  // SMB runs WIFI_AP mode — must use AP interface
    peer.encrypt = false;

    esp_err_t err = esp_now_add_peer(&peer);
    if (err != ESP_OK && err != ESP_ERR_ESPNOW_EXIST) {
        Serial.printf("ESP-NOW: esp_now_add_peer failed: %s\n", esp_err_to_name(err));
        return false;
    }
    return true;
}

void EspNowComms::removePeer(const uint8_t* mac) {
    if (esp_now_is_peer_exist(mac)) {
        esp_now_del_peer(mac);
    }
}

// ============================================================
void EspNowComms::setChannel(uint8_t channel) {
    setWiFiChannel(channel);
}

// ============================================================
// NVS
// ============================================================

void EspNowComms::loadFromNVS() {
    Preferences prefs;
    if (prefs.begin(NVS_ESPNOW_NS, /*readOnly=*/true)) {
        _hasPairedMac = prefs.getBool("paired", false);
        if (_hasPairedMac) {
            size_t n = prefs.getBytes("wmb_mac", _wmbMac, 6);
            if (n != 6) {
                _hasPairedMac = false;   // Corrupt entry — treat as unpaired
            }
            _wmbChannel = prefs.getUChar("wmb_ch", 1);
        }
        prefs.end();
    }
}

void EspNowComms::saveToNVS() {
    Preferences prefs;
    if (prefs.begin(NVS_ESPNOW_NS, /*readOnly=*/false)) {
        prefs.putBool ("paired",  _hasPairedMac);
        prefs.putBytes("wmb_mac", _wmbMac, 6);
        prefs.putUChar("wmb_ch",  _wmbChannel);
        prefs.end();
    }
}
