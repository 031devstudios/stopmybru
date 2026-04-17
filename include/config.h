#pragma once

// ============================================================
// StopMyBru — Hardware pin definitions and compile-time constants
// Board: Seeed XIAO ESP32-S3
// ============================================================

// ---- GPIO pins -----------------------------------------------
// Relay output on D1 (GPIO2) — a safe general-purpose pin
#define RELAY_GPIO          2

// Onboard yellow user LED on XIAO ESP32-S3 (active-LOW)
#define STATUS_LED_GPIO     21
#define STATUS_LED_ON       LOW    // Write LOW to illuminate
#define STATUS_LED_OFF      HIGH   // Write HIGH to extinguish

// ---- Relay defaults ------------------------------------------
#define DEFAULT_SETPOINT_G  36.0f  // Default cut-off: 36 g
// false = active-LOW (GPIO LOW energises relay) — suits most relay boards
// true  = active-HIGH (GPIO HIGH energises relay) — set via WMB webserver
#define DEFAULT_INVERT      false

// ---- Safety timeout ------------------------------------------
// If SMB receives no weight update for this long while the relay is ON,
// it turns the relay OFF as a fail-safe (prevents unattended over-extraction)
#define RELAY_SAFETY_TIMEOUT_MS   30000   // 30 s

// ---- ESP-NOW / pairing ---------------------------------------
#define PAIRING_TIMEOUT_MS         30000  // 30 s scan window before giving up
#define CHANNEL_SCAN_MIN           1
#define CHANNEL_SCAN_MAX           13
#define CHANNEL_SCAN_DWELL_MS      200    // Time spent on each channel per hop
#define PAIRING_CONFIRM_TIMEOUT_MS 5000   // Wait for CONFIRM after sending RESPONSE
#define STATUS_ACK_INTERVAL_MS     2000   // Send STATUS_ACK every 2 s when paired

// ---- WiFi / mDNS ---------------------------------------------
#define AP_PASSWORD         ""            // Open AP — no password
#define MDNS_HOSTNAME       "stopmybru"   // http://stopmybru.local

// ---- NVS namespaces ------------------------------------------
#define NVS_RELAY_NS        "relay"
#define NVS_ESPNOW_NS       "espnow"
