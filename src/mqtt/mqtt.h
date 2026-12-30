/*
 * SmallOLED-PCMonitor - MQTT
 *
 * Makes the display a device in Home Assistant, by way of its MQTT discovery:
 * a light for the panel, selects for the clock style and the screen, a button
 * and a firmware update. With a broker set up the light takes the place of
 * night mode: Home Assistant decides when the panel is on.
 */

#ifndef MQTT_H
#define MQTT_H

#include <Arduino.h>

enum MqttStatus : uint8_t {
  MQTT_WAITING = 0,   // connecting
  MQTT_OK,
  MQTT_NO_CONNECTION,
  MQTT_BAD_LOGIN,
};

// Call from loop()
void mqttLoop();

bool mqttConfigured();
MqttStatus mqttStatus();

// Call after the broker settings changed
void mqttSettingsChanged();
// Call after any other change: the names and options in Home Assistant follow
void mqttAnnounce();

// The panel was switched: remember it for the next start
void mqttSaveSoon();

#endif // MQTT_H
