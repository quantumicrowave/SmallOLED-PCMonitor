# SmallOLED for Home Assistant

An animated clock and Home Assistant display for a 128x64 OLED on an ESP32-C3 or ESP32-S3.

This is a fork of [Keralots/SmallOLED-PCMonitor](https://github.com/Keralots/SmallOLED-PCMonitor), which does the hard part: the clocks, the web page, WiFi setup and the display drivers. This fork removes the PC stats, audio visualizer and game mode, and uses the space for Home Assistant. Hardware, wiring, case and first-time flashing are described in the [original README](README_UPSTREAM.md); its sections on the companion app, visualizer and game mode do not apply here, and neither do the web flasher and firmware images under `docs/` and `release/`, which contain the original firmware.

![Room clock, printer and now playing screens](img/home-assistant-screens.png)

## What it shows

- **Clocks**: all the animated clocks and the weather clock of the original, plus **Room**, which shows the temperature and humidity in large digits. Singly or as a custom rotation.
- **Room temperature and humidity in every clock**: an option of each clock, worked into its own game. They are the shields in Space Invaders, the pellets Pac-Man eats, the clouds the dinosaur runs under. Off by default.
- **3D printer**: time left, percentage, finishing time, job name and current stage of a Bambu Lab printer, through the [Bambu Lab integration](https://github.com/greghesp/ha-bambulab). Appears by itself when a print starts and stays five minutes after it ends. The top strip flashes for the first five minutes of a pause or failure, then stays lit.
- **Now playing**: title, artist and position of any media player. Appears by itself while something plays. With a print running too, the two take turns.

**Night mode** (Display page) dims the display during the hours you set while a light is on, and turns it off once all the lights you list are off.

**MQTT** (Home Assistant page) puts the display in Home Assistant as a device, and replaces night mode: automations decide when the panel is on and how bright, and it reacts at once. See [MQTT](#mqtt).

## Setup

1. In Home Assistant open your profile, **Security**, and create a **long-lived access token**. It carries all rights of its user, so a separate user without admin rights is a good idea.
2. Open the device's web page, **Home Assistant**, and fill in the address (`http://192.168.1.10:8123`), the token and the entities you want. Entity ids are under **Developer tools > States**.
3. For the printer, enter only its **Print status** sensor, such as `sensor.a1_print_status`. The other sensors are found from that name, in the languages Home Assistant builds entity ids in.
4. Save. The tag beside each heading says whether that part is connected.

Only plain `http` on the local network is supported, so the token crosses your network unencrypted. The device never shows the token again, leaves it out of exported configs, and requires it again when the address changes.

| Data | Read every |
|---|---|
| Room | 30 s |
| Printer | 10 s |
| Media player | 4 s |
| Lights | 5 s, at night only |

## MQTT

With an MQTT broker the display becomes a device in Home Assistant. You need the **MQTT** integration and a broker, usually the **Mosquitto broker** add-on. On the device's **Home Assistant** page enter the broker's address (with the add-on that is Home Assistant's own) and a user and password; the add-on accepts any Home Assistant user. The device then appears by itself, without any YAML:

| Entity | What it does |
|---|---|
| Light, named after the device | Switches the panel and sets its brightness. The state survives a restart and a broker that is down |
| **Clock face** | The clock style, or the custom rotation |
| **Screen** | Automatic, or keeps the clock, printer or player up until you choose again. A press of the button still goes first, for the hold time |
| **Next screen** | The same as a press of the button. With the light off it lights the panel for ten seconds |
| **Firmware** | Shows and installs new versions |

Night mode is out of use while MQTT is set up. This automation turns the display off the way night mode did, without the delay:

```yaml
alias: Display off at night when the bedroom light is off
triggers:
  - trigger: state
    entity_id: light.bedroom
    to: ["on", "off"]
  - trigger: time
    at: ["23:00:00", "07:00:00"]
actions:
  - action: >-
      light.turn_{{ 'off' if is_state('light.bedroom', 'off')
      and (now().hour >= 23 or now().hour < 7) else 'on' }}
    target:
      entity_id: light.smalloled
```

Being a light, the display also goes off with everything in its area. Leave it out of any light group that decides whether it should be on. Clearing the broker address removes the device from Home Assistant and brings night mode back. Only unencrypted MQTT is supported.

## Button

A press moves through clock, printer and player, and your choice stays for two minutes (adjustable) before the display goes back to choosing by itself. When the display is asleep, the first press wakes it for ten seconds. This works with the TTP223 touch sensor on the device and with any button in Home Assistant:

```yaml
# configuration.yaml
rest_command:
  oled_next_screen:
    url: "http://smalloled.local/api/screen/next"
```

```yaml
# automation: use your own button's trigger
triggers:
  - trigger: state
    entity_id: event.desk_button_action
actions:
  - action: rest_command.oled_next_screen
```

If `smalloled.local` does not resolve in Home Assistant, use the device's IP address.

## Updates

The device looks for a new version in the `firmware` branch of this repository every six hours and installs it between 4 and 5 in the morning. This can be switched off on the Maintenance page, which also has an Install button for doing it right away. The download uses verified HTTPS. A new version has to run for a minute on your network before it is kept; otherwise the device goes back to the previous one and does not try that version again.

To publish a version, raise `FIRMWARE_VERSION` in `src/config/config.h`, commit, and run `python publish.py`. It builds every variant and pushes them to the `firmware` branch. In a fork, change `UPDATE_BASE_URL` in `src/update/updater.h` first.

## HTTP API

| Endpoint | Action |
|---|---|
| `/api/screen/next` | One press of the button |
| `/api/screen?name=clock\|printer\|media\|auto` | Show one screen, or go back to automatic |
| `/api/clock/style?id=<id>` | Switch the clock, 30 is Room |
| `/api/display/on`, `/api/display/off` | Display power |
| `/api/display/brightness?value=0-100` | Brightness |
| `/api/update` | Installed and newest version, and the state of the last check |
| `/api/status` | State as JSON, including `screen`, `sleepHours` (night mode is on now), `sleeping` (off because the lights are, or because Home Assistant switched it off), `mqttStatus` and the connection state of each group |

All are GET requests without a login, for use on your own network. The other clock style ids are those of the original.

## Building

```bash
pio run -e oled-096      # 0.96" SSD1306, ESP32-C3
pio run -e oled-13       # 1.3" SH1106
pio run -e oled-154      # 1.54" CH1116
```

Add `-s3` for the ESP32-S3. `python release.py` builds every variant and writes installable images to `release/`.

## Credits

Based on SmallOLED-PCMonitor by [Keralots](https://github.com/Keralots). Its license and trademark notes are in the [original README](README_UPSTREAM.md#license).
