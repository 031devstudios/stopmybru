#pragma once
#include <Arduino.h>

// ============================================================
// RelayController — Manages the physical relay GPIO and the
// weight-based cut-off logic.
//
// Logic model:
//   invert=false (default, active-LOW board):
//     relay ON  → GPIO LOW
//     relay OFF → GPIO HIGH
//   invert=true (active-HIGH board):
//     relay ON  → GPIO HIGH
//     relay OFF → GPIO LOW
//
// Settings (setpoint & invert) are persisted to NVS so they
// survive power cycles and arrive from WMB via CONFIG_UPDATE.
// ============================================================

class RelayController {
public:
    RelayController(uint8_t relayPin, uint8_t ledPin);

    // Call once in setup() — configures GPIO and loads NVS settings
    void begin();

    // Explicitly turn the relay on or off
    void setRelay(bool on);

    // Flip active-HIGH / active-LOW logic; persists to NVS
    void setInvert(bool invert);

    // Update the weight cut-off setpoint; persists to NVS
    void setSetpoint(float grams);

    // Feed a live weight reading; returns true if the relay was
    // tripped OFF because weight >= setpoint
    bool updateWeight(float grams);

    // Call from loop() — turns relay OFF if no weight update has
    // arrived for RELAY_SAFETY_TIMEOUT_MS and relay is currently ON
    void checkTimeout();

    // ---- Getters ----
    bool  isRelayOn()    const { return _relayOn;    }
    bool  isInverted()   const { return _invert;     }
    float getSetpoint()  const { return _setpoint;   }
    float getLastWeight() const { return _lastWeight; }

    // True when a weight update was received recently (within timeout)
    bool isWeightValid() const;

    // ---- NVS persistence ----
    void loadFromNVS();
    void saveToNVS();

private:
    uint8_t       _relayPin;
    uint8_t       _ledPin;
    bool          _relayOn        = false;
    bool          _invert         = false;
    float         _setpoint       = 36.0f;
    float         _lastWeight     = 0.0f;
    unsigned long _lastWeightTime = 0;     // millis() of last updateWeight()

    // Applies _relayOn + _invert to the physical GPIO
    void applyOutput();
};
