#include "RelayController.h"
#include "config.h"
#include <Preferences.h>

RelayController::RelayController(uint8_t relayPin, uint8_t ledPin)
    : _relayPin(relayPin), _ledPin(ledPin) {}

void RelayController::begin() {
    pinMode(_relayPin, OUTPUT);
    pinMode(_ledPin,   OUTPUT);

    loadFromNVS();

    // Always boot with relay OFF — safe state regardless of NVS
    _relayOn = false;
    applyOutput();

    Serial.printf("RelayController: setpoint=%.1fg  invert=%s  gpio=%d\n",
                  _setpoint,
                  _invert ? "active-HIGH" : "active-LOW (default)",
                  _relayPin);
}

void RelayController::setRelay(bool on) {
    _relayOn = on;
    applyOutput();
    if (on) {
        // Reset the safety-timeout clock whenever the relay is turned on
        _lastWeightTime = millis();
    }
    Serial.printf("Relay: %s\n", on ? "ON" : "OFF");
}

void RelayController::setInvert(bool invert) {
    _invert = invert;
    applyOutput();   // Re-apply immediately with new logic
    saveToNVS();
    Serial.printf("Relay logic: %s\n", invert ? "active-HIGH" : "active-LOW (default)");
}

void RelayController::setSetpoint(float grams) {
    _setpoint = grams;
    saveToNVS();
    Serial.printf("Relay setpoint: %.1f g\n", grams);
}

bool RelayController::updateWeight(float grams) {
    _lastWeight     = grams;
    _lastWeightTime = millis();

    if (_relayOn && grams >= _setpoint) {
        Serial.printf("Weight %.1fg >= setpoint %.1fg — relay OFF\n", grams, _setpoint);
        setRelay(false);
        return true;  // Caller (EspNowComms) can send STATUS_ACK immediately
    }
    return false;
}

void RelayController::checkTimeout() {
    if (!_relayOn || _lastWeightTime == 0) return;

    if (millis() - _lastWeightTime >= RELAY_SAFETY_TIMEOUT_MS) {
        Serial.println("Safety timeout: no weight update received — relay OFF");
        setRelay(false);
    }
}

bool RelayController::isWeightValid() const {
    return (_lastWeightTime > 0) &&
           ((millis() - _lastWeightTime) < RELAY_SAFETY_TIMEOUT_MS);
}

// ---- Private ------------------------------------------------

void RelayController::applyOutput() {
    // invert=false (active-LOW default): LOW energises the relay
    //   relayOn=true  → GPIO LOW
    //   relayOn=false → GPIO HIGH
    // invert=true (active-HIGH): HIGH energises the relay
    //   relayOn=true  → GPIO HIGH
    //   relayOn=false → GPIO LOW
    if (_invert) {
        digitalWrite(_relayPin, _relayOn ? HIGH : LOW);
    } else {
        digitalWrite(_relayPin, _relayOn ? LOW  : HIGH);
    }

    // Status LED mirrors logical relay state
    digitalWrite(_ledPin, _relayOn ? STATUS_LED_ON : STATUS_LED_OFF);
}

// ---- NVS ---------------------------------------------------

void RelayController::loadFromNVS() {
    Preferences prefs;
    if (prefs.begin(NVS_RELAY_NS, /*readOnly=*/true)) {
        _setpoint = prefs.getFloat("setpoint", DEFAULT_SETPOINT_G);
        _invert   = prefs.getBool ("invert",   DEFAULT_INVERT);
        prefs.end();
    }
}

void RelayController::saveToNVS() {
    Preferences prefs;
    if (prefs.begin(NVS_RELAY_NS, /*readOnly=*/false)) {
        prefs.putFloat("setpoint", _setpoint);
        prefs.putBool ("invert",   _invert);
        prefs.end();
    }
}
