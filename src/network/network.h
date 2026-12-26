/*
 * SmallOLED-PCMonitor - Network Module
 *
 * WiFi connection management and NTP sync.
 */

#ifndef NETWORK_H
#define NETWORK_H

#include <WiFi.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include "../config/config.h"

// ========== Global Network Objects ==========
extern WiFiManager wifiManager;

// ========== Network Functions ==========

// Initialize WiFi
void initNetwork();

// Initialize mDNS service discovery
void initMDNS();

// Apply static IP settings if configured
void applyStaticIP();

// Initialize NTP time synchronization
void initNTP();

// Apply timezone settings
void applyTimezone();

// WiFi reconnection handling
void handleWiFiReconnection();

// Display connection status screens
void displaySetupInstructions();
void displayConnecting();
void displayConnected();

// WiFi callbacks for WiFiManager
void configModeCallback(WiFiManager *myWiFiManager);
void saveConfigCallback();

// Manual WiFi connection (for hardcoded credentials)
bool connectManualWiFi(const char* ssid, const char* password);

#if QR_SETUP_ENABLED
void displayQRCodeSetup();
#endif

// BLE provisioning (optional — see user_config.h BLE_SETUP_ENABLED)
#include "ble_setup.h"

#endif // NETWORK_H
