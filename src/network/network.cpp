/*
 * SmallOLED-PCMonitor - Network Module
 *
 * WiFi connection management and NTP sync.
 */

#include "network.h"
#include "../display/display.h"
#include "../utils/utils.h"
#include "../timezones.h"
#include "improv_setup.h"
#include <Preferences.h>

#if QR_SETUP_ENABLED
#include "qrcode.h"
#endif

// Global network objects
WiFiManager wifiManager;
extern Preferences preferences;

// ========== WiFi Callbacks ==========
void configModeCallback(WiFiManager *myWiFiManager) {
  Serial.println("Config mode entered");
  Serial.println(WiFi.softAPIP());

  // Cap the setup AP's TX power. On mis-tuned ESP32-C3 clones full power makes
  // the AP beacons undecodable (invisible SSID) and can brownout the board;
  // the portal is close-range anyway, so this only helps (see user_config.h).
  WiFi.setTxPower(WIFI_AP_TX_POWER);

  if (displayAvailable) {
    // The setup screen has to be readable even if a dim schedule (or the boot
    // hold that assumes night while there is no clock) has the panel dark.
    ensureDisplayVisible();
#if QR_SETUP_ENABLED
    displayQRCodeSetup();
#else
    displaySetupInstructions();
#endif
  }
}

void saveConfigCallback() {
  if (displayAvailable) {
    displayConnecting();
  }
}

// ========== Static IP Application ==========
void applyStaticIP() {
  if (settings.useStaticIP) {
    IPAddress local_IP, gateway_IP, subnet_IP, dns1_IP;

    if (local_IP.fromString(settings.staticIP) &&
        gateway_IP.fromString(settings.gateway) &&
        subnet_IP.fromString(settings.subnet) &&
        dns1_IP.fromString(settings.dns1)) {

      Serial.println("Configuring Static IP...");
      Serial.print("IP: "); Serial.println(local_IP);
      Serial.print("Gateway: "); Serial.println(gateway_IP);
      Serial.print("Subnet: "); Serial.println(subnet_IP);
      Serial.print("DNS1: "); Serial.println(dns1_IP);

      wifiManager.setSTAStaticIPConfig(local_IP, gateway_IP, subnet_IP, dns1_IP);
    } else {
      Serial.println("Invalid static IP configuration, using DHCP");
    }
  }
}

// ========== Manual WiFi Connection ==========
bool connectManualWiFi(const char* ssid, const char* password) {
  if (displayAvailable) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(10, 20);
    display.println("Connecting to");
    display.setCursor(10, 35);
    display.println(ssid);
    display.display();
  }

  WiFi.mode(WIFI_STA);

  // Apply static IP configuration if enabled
  if (settings.useStaticIP) {
    IPAddress local_IP, gateway_IP, subnet_IP, dns1_IP, dns2_IP;

    if (local_IP.fromString(settings.staticIP) &&
        gateway_IP.fromString(settings.gateway) &&
        subnet_IP.fromString(settings.subnet) &&
        dns1_IP.fromString(settings.dns1)) {

      dns2_IP.fromString(settings.dns2);

      Serial.println("Configuring Static IP for manual WiFi...");
      if (!WiFi.config(local_IP, gateway_IP, subnet_IP, dns1_IP, dns2_IP)) {
        Serial.println("Static IP configuration failed!");
      }
    } else {
      Serial.println("Invalid static IP configuration, using DHCP");
    }
  }

  WiFi.begin(ssid, password);

  int attempts = 0;
  int maxAttempts = 30;

  while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts) {
    delay(1000);
    attempts++;

    if (displayAvailable && attempts % 5 == 0) {
      display.clearDisplay();
      display.setTextSize(1);
      display.setCursor(10, 20);
      display.println("Connecting...");
      display.setCursor(10, 35);
      display.print("Attempt: ");
      display.print(String(attempts).c_str());
      display.print("/");
      display.println(String(maxAttempts).c_str());
      display.display();
    }
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    return true;
  } else {
    Serial.println("WiFi Connection Failed!");
    return false;
  }
}

// ========== Network Initialization ==========
void initNetwork() {
  // Apply static IP if configured
  applyStaticIP();

  // Configure WiFiManager
  wifiManager.setConnectTimeout(30);
  wifiManager.setConfigPortalTimeout(180);
  wifiManager.setAPCallback(configModeCallback);
  wifiManager.setSaveConfigCallback(saveConfigCallback);
  wifiManager.setDebugOutput(false);

#if IMPROV_SETUP_ENABLED
  // Run the config portal non-blocking so we can pump the Improv-Serial
  // listener in parallel (the web-flasher "Configure WiFi" path). setup() still
  // blocks here until WiFi connects or the portal times out - see the loop
  // below - so the rest of boot behaves exactly as before.
  wifiManager.setConfigPortalBlocking(false);
#endif

  bool connected = (strlen(AP_PASSWORD) > 0)
    ? wifiManager.autoConnect(AP_NAME, AP_PASSWORD)
    : wifiManager.autoConnect(AP_NAME);

#if IMPROV_SETUP_ENABLED
  if (!connected) {
    // autoConnect() started the captive portal (non-blocking). On genuinely
    // fresh devices (no stored SSID) also open an Improv-Serial window so a
    // browser that just flashed via the web flasher can push credentials over
    // USB. Returning users who only mistyped a password get the AP portal
    // alone - they need to fix what they typed, not a serial dialog over a
    // port that may not even be connected anymore.
    bool freshDevice = !wifiManager.getWiFiIsSaved();
    if (freshDevice) {
      improvSetupBegin(IMPROV_SETUP_WINDOW_MS);
    }

    while (!connected && wifiManager.getConfigPortalActive()) {
      // Service the captive portal (DNS + web server).
      if (wifiManager.process()) {
        connected = true;
        break;
      }
      // Service Improv-Serial. On success the library has already saved the
      // credentials and connected STA, so restart for a clean STA-only boot.
      if (freshDevice && improvSetupTick()) {
        Serial.println("Improv: credentials received, restarting");
        Serial.flush();
        delay(200);  // let the response reach the browser before reset
        ESP.restart();
      }
      delay(5);
    }
    improvSetupEnd();
  }
#endif

  if (!connected) {
    Serial.println("Failed to connect and hit timeout");
    if (displayAvailable) {
      display.clearDisplay();
      display.setCursor(10, 20);
      display.println("WiFi Timeout!");
      display.setCursor(10, 35);
      display.println("Restarting...");
      display.display();
    }
    delay(3000);
    ESP.restart();
  }

  Serial.println("WiFi Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  // Set WiFi TX power for connected operation (full range by default; lower via
  // WIFI_STA_TX_POWER in user_config.h if a clone board brownouts/drops STA).
  WiFi.setTxPower(WIFI_STA_TX_POWER);

  // Start mDNS for app discovery
  initMDNS();
}

// ========== mDNS Service Discovery ==========
void initMDNS() {
  MDNS.end();  // Stop any previous mDNS instance
  if (MDNS.begin(settings.deviceName)) {
    MDNS.addService("http", "tcp", 80);
    MDNS.addServiceTxt("http", "tcp", "version", FIRMWARE_VERSION);
    MDNS.addServiceTxt("http", "tcp", "model", "SmallOLED");
    MDNS.addServiceTxt("http", "tcp", "mac", WiFi.macAddress().c_str());
    Serial.printf("mDNS started: %s.local\n", settings.deviceName);
  } else {
    Serial.println("mDNS failed to start");
  }
}

// ========== NTP Functions ==========
void applyTimezone() {
  // NTP servers: use configured values, falling back to compiled defaults when
  // empty. Secondary is optional - pass nullptr so SNTP skips a blank slot.
  const char* ntp1 = strlen(settings.ntpServer1) > 0 ? settings.ntpServer1
                                                      : NTP_SERVER_PRIMARY;
  const char* ntp2 = strlen(settings.ntpServer2) > 0 ? settings.ntpServer2
                                                      : nullptr;

  // If timezone string is set, use automatic DST with configTzTime()
  if (strlen(settings.timezoneString) > 0) {
    configTzTime(settings.timezoneString, ntp1, ntp2);
    Serial.printf("Timezone set (automatic DST): %s\n", settings.timezoneString);
  }
  else {
    // Fallback: Try to map old GMT offset to default timezone
    const char* defaultTz = getDefaultTimezoneForOffset(settings.gmtOffset);
    if (defaultTz != nullptr) {
      configTzTime(defaultTz, ntp1, ntp2);
      Serial.printf("Auto-detected timezone: %s\n", defaultTz);
    }
    else {
      // Ultimate fallback: Manual offset without DST
      int gmtOffset_sec = settings.gmtOffset * 60;
      configTime(gmtOffset_sec, 0, ntp1, ntp2);
      Serial.printf("Manual offset (no DST): GMT%+d\n", settings.gmtOffset / 60);
    }
  }
  Serial.printf("NTP servers: %s, %s\n", ntp1, ntp2 ? ntp2 : "(none)");
}

void initNTP() {
  applyTimezone();
  ntpSynced = false;

  if (displayAvailable) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(10, 20);
    display.println("Syncing time...");
    display.display();
  }

  struct tm timeinfo;
  for (int i = 0; i < 30; i++) {
    if (getLocalTime(&timeinfo, 100)) {
      if (timeinfo.tm_year > 120) {
        ntpSynced = true;
        lastNtpSyncTime = millis();
        Serial.println("NTP time synchronized successfully");
        break;
      }
    }
    delay(100);
  }

  if (!ntpSynced) {
    Serial.println("NTP sync pending, will retry in background");
  }
}

// ========== WiFi Reconnection Handling ==========
// Reconnection interval in milliseconds (try every 30 seconds)
#define WIFI_RECONNECT_INTERVAL 30000

void handleWiFiReconnection() {
  static unsigned long lastReconnectAttempt = 0;

  if (WiFi.status() != WL_CONNECTED) {
    // Update global flag for icon display
    wifiConnected = false;

    if (wifiDisconnectTime == 0) {
      wifiDisconnectTime = millis();
      Serial.println("WiFi disconnected");
    }

    // Periodic reconnection attempt every 30 seconds
    unsigned long currentMillis = millis();
    if (currentMillis - lastReconnectAttempt > WIFI_RECONNECT_INTERVAL) {
      Serial.println("Attempting WiFi reconnection...");
      WiFi.reconnect();
      lastReconnectAttempt = currentMillis;
    }

    // NOTE: Auto-reboot removed - device continues as clock-only
    // NOTE: Display drawing removed - clock functions show small icon instead
  } else {
    // WiFi is connected
    wifiConnected = true;

    if (wifiDisconnectTime != 0) {
      Serial.println("WiFi reconnected successfully!");
      Serial.print("IP Address: ");
      Serial.println(WiFi.localIP());
      wifiDisconnectTime = 0;
      ntpSynced = false;  // Force NTP resync after reconnection
      applyTimezone();    // Restart SNTP client and reapply timezone
      initMDNS();         // Re-register mDNS after reconnection
    }
  }
}

// ========== Display Status Screens ==========
void displaySetupInstructions() {
  display.clearDisplay();
  display.setTextSize(1);

  display.setCursor(20, 0);
  display.println("WiFi Setup");
  display.drawLine(0, 10, 128, 10, DISPLAY_WHITE);

  display.setCursor(0, 14);
  display.println("1.Connect to WiFi:");

  display.setCursor(0, 26);
  display.print("  ");
  display.println(AP_NAME);

  display.setCursor(0, 38);
  if (strlen(AP_PASSWORD) > 0) {
    display.print("  Pass: ");
    display.println(AP_PASSWORD);
  } else {
    display.println("  (no password)");
  }

  display.setCursor(0, 50);
  display.println("2.Open 192.168.4.1");

  display.display();
}

#if QR_SETUP_ENABLED
void displayQRCodeSetup() {
  // WiFi QR format: open AP uses T:nopass, secured uses T:WPA
  char qrData[80];
  if (strlen(AP_PASSWORD) > 0) {
    snprintf(qrData, sizeof(qrData), "WIFI:T:WPA;S:%s;P:%s;;", AP_NAME, AP_PASSWORD);
  } else {
    snprintf(qrData, sizeof(qrData), "WIFI:T:nopass;S:%s;;", AP_NAME);
  }

  // QR Version 3 = 29x29 modules, fits 53 alphanumeric chars with ECC_LOW
  QRCode qrcode;
  uint8_t qrcodeBytes[qrcode_getBufferSize(3)];
  qrcode_initText(&qrcode, qrcodeBytes, 3, ECC_LOW, qrData);

  display.clearDisplay();

  // Layout: text on left, QR code on right
  // QR: 29x29 modules * 2px = 58x58 pixels, right-aligned, vertically centered
  const uint8_t qrSize = qrcode.size;       // 29 for Version 3
  const uint8_t pixelSize = 2;              // 2x2 pixels per module
  const uint8_t qrDisplaySize = qrSize * pixelSize;  // 58 pixels
  const uint8_t qrX = SCREEN_WIDTH - qrDisplaySize - 1;  // right side with 1px margin
  const uint8_t qrY = (SCREEN_HEIGHT - qrDisplaySize) / 2;  // vertically centered

  // Draw QR code
  for (uint8_t y = 0; y < qrSize; y++) {
    for (uint8_t x = 0; x < qrSize; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        display.fillRect(qrX + (x * pixelSize), qrY + (y * pixelSize),
                         pixelSize, pixelSize, DISPLAY_WHITE);
      }
    }
  }

  // Text labels on the left side (68px available, ~11 chars at 6px each)
  display.setTextSize(1);
  display.setCursor(0, 4);
  display.println("Scan QR");
  display.setCursor(0, 14);
  display.println("to join");
  display.setCursor(0, 24);
  display.println("WiFi");

  display.setCursor(0, 42);
  display.println("Open:");
  display.setCursor(0, 52);
  display.println("192.168.4.1");

  display.display();
}
#endif

void displayConnecting() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(20, 25);
  display.println("Connecting to");
  display.setCursor(30, 40);
  display.println("WiFi...");
  display.display();
}

void displayConnected() {
  display.clearDisplay();
  display.setTextSize(1);

  display.setCursor(25, 4);
  display.println("Connected!");

  display.setCursor(8, 18);
  display.println("IP (for Python):");

  String ip = WiFi.localIP().toString();
  int ip_width = ip.length() * 6;
  int ip_x = (SCREEN_WIDTH - ip_width) / 2;
  display.setCursor(ip_x, 30);
  display.println(ip.c_str());

  display.drawLine(0, 42, 128, 42, DISPLAY_WHITE);

  display.setCursor(4, 48);
  display.println("Open IP in browser");
  display.setCursor(12, 56);
  display.println("to change settings");

  display.display();
}
