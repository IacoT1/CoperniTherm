# Installation and setup

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/install.md)

From the first installation to Home Assistant, the settings backup and the factory defaults.

## Ready-made firmware

**From the browser** (Chrome, Edge or Firefox 151 and later, on a computer): open the [installation page](https://iacot1.github.io/CoperniTherm/), connect the board, choose it and press *Install*. Then go on with the [first setup](#first-setup).

![Installing on an AtomS3 Lite, with the real times](../img/install.jpg)

**From the files** of the [latest release](https://github.com/IacoT1/CoperniTherm/releases/latest). The name says the board and the purpose:

| Board | File |
|---|---|
| M5Stack AtomS3 Lite | `CoperniTherm_M5Stack-AtomS3-Lite_v…` |
| ESP32-S3-Zero (ESP32-S3FH4R2) | `CoperniTherm_ESP32-S3-Zero_v…` |
| Shelly 1 Gen3 | `CoperniTherm_Shelly-1-Gen3_v…` |
| Shelly 1 Gen4 | `CoperniTherm_Shelly-1-Gen4_v…` |

- `…_FIRST-INSTALL.bin`: for a board without CoperniTherm. It is written at address 0, with the installation page or with `esptool.py write_flash 0x0 <file>`.
- `…_UPDATE.bin`: for a thermostat that already has CoperniTherm, in *Settings → System → Firmware update*. The settings are kept. The page reads the file before loading it: a file of another board, or one for the first installation, is refused.
- ESP32-S3-Zero: from v1.18.0 the firmware slots are 1.94 MB instead of 1.75 MB. A board installed before keeps updating with `…_UPDATE.bin` while the firmware fits the old slots; otherwise the update is refused and the board keeps its version. The new slots come with `…_FIRST-INSTALL.bin` on an erased board (the installation page erases it; with esptool, run `erase_flash` first), so download the [settings backup](#settings-backup) first.

These files are the same for everybody and contain no secrets. Home Assistant connects without asking for a key, and so can any program on the home network: to have your own key, build the firmware.

## Wiring (editable in `substitutions`)

| Function | Smart Thermostat (ESP32-S3) | Thermostat-M5 (AtomS3 Lite) | Thermostat-Shelly1G3 | Thermostat-Shelly1G4 | Notes |
|---|---|---|---|---|---|
| ENV III SDA | GPIO1 | GPIO2 (Grove) | GPIO21 (header pin 2, adapter v2.0) | GPIO16 (header pin 2, adapter v2.0) | SHT30 0x44, QMP6988 0x70 |
| ENV III SCL | GPIO2 | GPIO1 (Grove) | GPIO9 (header pin 6, adapter v2.0) | GPIO9 (header pin 6, adapter v2.0) | |
| Relay | GPIO5 | GPIO39 | GPIO5 | GPIO5 | `relay_inverted: "true"` for active-low modules |
| Reset button | GPIO4 | GPIO5 | GPIO4 (Shelly button) | GPIO4 (Shelly button) | button to GND, internal pull-up |
| Status LED | GPIO21 (WS2812) | GPIO35 (WS2812) | GPIO19 (red, on when low) | GPIO15 (on when low) | already on the board |
| SW input | — | — | GPIO10 | GPIO10 | SW terminal |
| Internal NTC | — | — | GPIO3 (ADC) | — (chip temperature) | board temperature |
| OpenTherm input (← adapter OUT) | GPIO7 | GPIO7 (header G7) | GPIO20 (header pin 3, U0RXD) | GPIO17 (header pin 3, U0RXD) | internal pull-up |
| OpenTherm output (→ adapter IN) | GPIO6 | GPIO8 (header G8) | GPIO6 (header pin 1, ESP_DBG_UART) | GPIO18 (header pin 1) | |

ENV III Grove cable: yellow = SDA, white = SCL, red = VCC, black = GND. On the AtomS3 Lite the Grove connector is all you need. On the ESP32-S3 board, power the module from the 3V3 pin, so the I²C lines never see 5 V. On the Shelly it plugs into the Grove connector of the OpenTherm adapter v2.0 (see [ENV III on the Shelly](hardware.md#env-iii-on-the-shelly-adapter-v20)).

If red and green of the LED look swapped, change `status_led_channel_colors` (default `GRB`, alternative `RGB`).

## Building it yourself

ESPHome **2026.7 or later** is needed.

1. Copy the whole folder into the ESPHome configuration directory (dashboard or CLI), and create `secrets.yaml` by copying `secrets.yaml.example`, with a new key for each project (the command to generate it is written in the file). Never publish `secrets.yaml`: it is excluded by `.gitignore`.
2. First flash over USB: `esphome run smart-thermostat.yaml` or `esphome run thermostat-m5.yaml` (for the Shelly see [Shelly 1 Gen3 version](hardware.md#shelly-1-gen3-version) and [Shelly 1 Gen4 version](hardware.md#shelly-1-gen4-version)). On the ESP32-S3 board, if the port is not seen, hold BOOT while plugging in the cable; on the AtomS3 Lite hold the side reset button for about 2 seconds (an internal green LED lights up).
3. Later updates: OTA from the dashboard/CLI, encrypted with the same key as the project's API (`ota: encryption:`). Without that key, the upload from the web UI (step 4) and USB flashing remain.
4. Or from the web UI: *Settings → System → Firmware update*. The file is the one of the [release](#ready-made-firmware), or comes from the ESPHome dashboard with *Install → Manual download → OTA format* (`.ota.bin`); from the command line, `esphome upload <file>.yaml --ota-platform web_server`. During the update the relay is OFF; the settings are kept; at the end the page reloads by itself when the device answers again.
   The version of the firmware (e.g. `1.20.0`) is shown with the model in *Settings → System*, followed by the ESPHome version used to build it, in the *Firmware version* entity of Home Assistant and in the `firmware` key of `<base>/config`.
   **Security**: the web upload is not covered by the encryption of the native OTA, so anyone on the LAN can upload a firmware. On an untrusted network, set a [web login](#web-login) or remove `- platform: web_server` under `ota:`. For the same reason ESPHome may show an informative warning while building.

The device name gets the MAC suffix (`smart-thermostat-a1b2c3`, `thermostat-m5-d4e5f6`), useful with several thermostats. In Home Assistant each project asks for its own key: `api_encryption_key` for Smart Thermostat, `api_encryption_key_m5` for Thermostat-M5, `api_encryption_key_shelly` for Thermostat-Shelly1G3 and Thermostat-Shelly1G4 (if you use your own `secrets.yaml`, add this key).

## First setup

1. On the M5 and the ESP32-S3 the installation page can set the WiFi over USB: if you did, go to step 3. Otherwise, at power-on the LED is **red** (on the Shelly it blinks once per second): the thermostat opens an open hotspot `smart-thermostat-xxxxxx`.
2. Connect to the hotspot: the captive portal opens (otherwise open `http://192.168.4.1`). Choose the network and type the password.
3. Once connected the hotspot switches off and the LED turns **green** (PID) or **cyan** (hysteresis). The web UI is at `http://smart-thermostat-xxxxxx.local` or at the assigned IP address, which *Settings → Network* of another CoperniTherm also shows.
4. After a reset the thermostat starts **off**: switch it on with the *Thermostat* button of the Home page.

If the saved network cannot be reached for 90 s, the hotspot comes back (so that the network can be changed) and the device keeps trying to connect. Temperature control keeps working without WiFi.

## Web login

By default anybody on the local network can open the web UI, change the settings and upload a firmware. The login has two passwords, set in *Settings → System → Web login*:

- **Installer password**: opens everything, *Settings* and the firmware upload included. Setting it switches the login on.
- **User password** (optional, only with the installer one): opens *Home* and *Schedule*; *Settings* stays greyed out and the thermostat refuses its commands. The user can change it with *Change password* at the bottom of the *Home* page.

The page asks only for the password, and recognizes the role from it. *Log out* is the last button of the menu at the top. The session lasts 30 days in that browser; after a restart of the thermostat the page asks for the password again. After 5 wrong passwords the thermostat waits 30 s.

- **To switch it off**, clear the installer password. **If you forget it**: factory reset with the button on the device.
- The connection is **not encrypted**: somebody able to listen to the network traffic could read the password at the login, the session and the data. It is a protection for the home network: do not expose the thermostat to the internet.
- It does not cover the [built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone), which has its own username and password, nor the Ecowitt HTTP receiver. The Home Assistant API has its own encryption key, if you built the firmware.
- Like the other passwords they can only be written: no page and no program can read them back. They cannot be changed over MQTT, and are not in the [settings backup](#settings-backup).
- With the login on, `esphome upload --ota-platform web_server` does not work: use the encrypted ESPHome update, which does not go through the web login.

## Home Assistant

The device is discovered by the ESPHome integration. With the [ready-made firmware](#ready-made-firmware) there is no key to type; with your own, enter the key of the project from `secrets.yaml` (`api_encryption_key`, `api_encryption_key_m5` or `api_encryption_key_shelly`). All entities (setpoint, modes, parameters, diagnostics) are available through the native API. The ESPHome `mqtt:` component is not used: no discovery and no automatic topics that could interfere with the custom topics.

The three *Profile data* text entities (configuration, disabled by default) hold the control profiles that are not active, as one line of numbers; the [settings backup](#settings-backup) uses them, and there is no need to touch them.

## Factory defaults

Thermostat OFF, Heating, *Custom* profile with the relay on (*Heat pump* and *Boiler* profiles as in the [profiles](control.md#control-profiles) table), hysteresis 0.5 °C, setpoint 20.0 °C (maximum 35 °C), manual setpoint (initial program as above, NTP `pool.ntp.org`, Italian time zone), ENV III source (Shelly: MQTT JSON), Ecowitt: gateway sensor and relative pressure, Ecowitt HTTP receiver on at port 8080, SW input disabled (Shelly), remote source timeout 120 s, offsets 0, altitude 0 m and pressure not reduced to sea level, Kp 0.5 / Ki 0.0005 / Kd 0, PID cycle 10 min, minimum ON/OFF 60 s, Tyreus-Luyben auto-tune with a 0.2 °C band, 3 measured cycles and maximum waits of 4 h rising and falling, MQTT disabled (port 1883, security None, topic prefix `copernitherm`, publish every 30 s), built-in MQTT server off (port 1883, anonymous access), relay not inverted, web login off, zones off (own room counted, valve opening time 180 s), OpenTherm off, flow from 30 to 60 °C, relay threshold 0 %, status LED on (Shelly too).

## Settings backup

There are many parameters, so the web UI can save them all to a file and load them back: *Settings → System → Settings backup*.

- **Download backup** saves a JSON file (`<device name>-settings-YYYYMMDD-HHMM.json`) on the computer or phone that shows the web UI. It contains every setting of the *Settings* page, the **weekly schedule** (all 7 days), the three **control profiles** with the one that is active, the switch *Thermostat* on or off, and, for information, name, MAC address, IP address and firmware version of the thermostat.
- **Not in the file**: the WiFi network and its password, *MQTT password*, *MQTT server password* and the [web login](#web-login) (enter them again by hand after restoring on a new thermostat). The file is plain text and contains the broker address and the MQTT user name: keep it like any configuration file.
- **Restore** reads the file, shows what it contains and asks for confirmation, then writes the values one at a time with a progress bar: first the ordinary settings, then the profile that was active and its parameters, then the other two profiles, last the switch *Thermostat*. Values that are already equal are not written again. At the end the thermostat restarts and the page reloads by itself. If some value cannot be written (after one retry), the page lists it and the thermostat does not restart: press *Restore* again.
- **On another thermostat** (a different MAC address in the file) the *MQTT client ID*, the *MQTT topic name*, the *Name*, the *Zone control* switch and the switch of the [built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone) of this one are kept, so two thermostats never end up with the same identity on the broker. If the file comes from the thermostat that runs the built-in server (broker left empty), the broker of this one becomes the IP address of that thermostat. Then check the *Ecowitt sensor* (each zone usually reads its own channel) and the broker.
- **Between models**: a file of the ESP32-S3 or M5 can be loaded on the Shelly and the other way round; the settings that this model does not have are left out, and a setting whose options differ is skipped and listed at the end.
- **Between languages**: the file uses its own keys, not the entity names, and the menus by position; a backup of the English version can be restored on the Italian version and vice versa.
