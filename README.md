# CoperniTherm – smart thermostat for ESPHome

[![tests](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml/badge.svg)](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml)

ESPHome firmware for a smart thermostat, in four versions that share the web interface and the control logic:

| Project | File | Board |
|---|---|---|
| **Smart Thermostat** | `smart-thermostat.yaml` | ESP32-S3FH4R2 (e.g. Waveshare ESP32-S3-Zero), 4 MB flash / 2 MB PSRAM, WS2812 LED |
| **Thermostat-M5** | `thermostat-m5.yaml` | M5Stack AtomS3 Lite C124 (ESP32-S3FN8), 8 MB flash, no PSRAM, WS2812 LED |
| **Thermostat-Shelly1G3** | `thermostat-shelly1g3.yaml` | Shelly 1 Gen3 (ESP-Shelly-C38F = ESP32-C3, 8 MB flash), dry-contact relay, SW input, internal NTC, red LED |
| **Thermostat-Shelly1G4** | `thermostat-shelly1g4.yaml` | Shelly 1 Gen4 (ESP-Shelly-C68F = ESP32-C6, 8 MB flash), dry-contact relay, SW input, LED |

The ESP32-S3 and M5 versions use the **M5Stack ENV III (U001-C)** module as local sensor: SHT30 (0x44, temperature and humidity) and QMP6988 (0x70, atmospheric pressure) on I²C. On the Shelly versions the ENV III is optional: it plugs into the Grove connector of the [OpenTherm adapter board](hardware/opentherm-adapter-shelly1/) v2.0 designed for this project, with the Shelly powered at 12 V DC SELV (see [ENV III on the Shelly](#env-iii-on-the-shelly-adapter-v20)). All of them can read the temperature from MQTT, as JSON, or directly from an **Ecowitt** gateway.

**English** · [Italiano](README.it.md)

![Home page](docs/img/home.png)

<p><img src="docs/img/phone.png" width="250" alt="Home page on a phone"> <img src="docs/img/opentherm.png" width="420" alt="OpenTherm boiler card"></p>

*Web interface screenshots taken from the test mock server (`tests/make_screenshots.py`), with simulated values.*

## How this project was made

This project is also an experiment: the firmware, the web interface, the tests and this documentation were written by **Claude**, an AI model made by Anthropic, over a series of conversations with the owner of the project. He set the requirements, chose and wired the hardware, compiled and installed every release, used it in his house and showed it to a heating installer, and each time reported what worked and what did not. The AI wrote the code and the documentation, and checked them on a PC before every release.

In practice:
- every statement in this document is meant to be checkable: the [Verification](#verification) section separates what was tested on real hardware from what was tested only in simulation;
- the tests in `tests/` are the working method: a thermal simulation of the control loop, the web interface in a browser against a server that imitates ESPHome, the MQTT server on real sockets, the OpenTherm line. GitHub Actions runs them on every change, together with an ESPHome build of every firmware;
- real hardware found what simulation could not: the pinout of the Shelly 1 Gen3 and Gen4 headers was measured with probe firmwares written for the purpose, and the filter of the SW input was corrected after a test on the device;
- the discussion with the installer produced the built-in MQTT server (many houses have no broker), the inverted relay (normally open zone valves) and the OpenTherm output.

The OpenTherm output has not been tested with a real boiler yet: reports are welcome, see [Contributing](#contributing).

### The name

The owner of the project calls artificial intelligence a *Copernican revolution*, and wanted to show that it can be used to build machines that work, for useful and peaceful purposes. *CoperniTherm* joins that idea to the thermostat. There is also a fire in the story: in *De revolutionibus* Copernicus named among his predecessors Philolaus, a Pythagorean of southern Italy who, almost two thousand years earlier, had moved the Earth away from the centre of the cosmos and put a fire there, which he called the hearth. A thermostat looks after the fire at the centre of a house.

## Features

- **Modern web UI** built into the firmware (nothing loaded from the internet): *Home* page with temperature, humidity, atmospheric pressure, dial and setpoint in 0.1 °C steps; *Schedule* page with the weekly program; *Settings* page with every parameter, live log, factory reset and **firmware update**.
- **Open hotspot + captive portal** for the WiFi setup; the hotspot switches itself off as soon as the connection succeeds.
- **Factory reset** from the web UI (with confirmation) or by holding the **physical button** for 5 s: erases everything (WiFi included) and restarts in hotspot mode.
- **Temperature source**, three choices:
  - **ENV III (SHT30 + QMP6988)** on I²C (on the Shelly only through the [OpenTherm adapter v2.0](#env-iii-on-the-shelly-adapter-v20));
  - **MQTT (JSON)**: a topic with `{"temperature": .., "humidity": .., "pressure": ..}` (humidity and pressure optional);
  - **Ecowitt**: the data of an Ecowitt gateway, sent **directly to the thermostat over HTTP** (no broker needed) or through MQTT, with a choice of the temperature sensor (gateway, external CH1…CH8, outdoor array) and of the pressure (relative or absolute), see [Ecowitt](#ecowitt).

  With a remote source, if no data arrives within the timeout (default 120 s) the thermostat switches **automatically** to the ENV III and goes back to the remote source when the data resumes; without a local sensor (a Shelly without the ENV III) the relay goes OFF. Humidity and pressure follow the active source; if the remote message does not contain them, the ENV III values are used. Separate calibration offsets for the local and the remote sensor (MQTT and Ecowitt share the same).
- **Sea-level pressure** (optional): with the *Altitude* set, the absolute pressure of the QMP6988 and/or the one received over MQTT can be reduced to sea level, with two separate switches (*Settings → Temperature source → Atmospheric pressure*).
- **Weekly schedule**: one setpoint for every hour of the 7 days, with *Manual* / *Schedule* mode; time from NTP (server chosen in the web UI) or, without it, from the Ecowitt gateway; see [Weekly schedule](#weekly-schedule).
- **Control**: hysteresis (0.1 °C steps) or **PID** with time-proportioned relay and **auto-tune** (relay method, Ziegler-Nichols / Tyreus-Luyben / No overshoot rules).
- **OpenTherm** for modulating boilers: with an OpenTherm adapter the PID computes the **flow temperature** and sends it to the boiler, instead of switching it on and off; the web UI shows flow, return, modulation, flame and faults read from the boiler. ON/OFF systems keep using the relay. See [OpenTherm](#opentherm-modulating-boilers).
- **Control profiles** *Heat pump*, *Boiler* and *Custom*: each one has its own control parameters and its own **output** (relay, MQTT, both, or OpenTherm), see [Control profiles](#control-profiles).
- **Heating or cooling**, selectable.
- **Fail-safe**: with any fault of the temperature sensors the relay is forced OFF (the pressure is only informative). On the Shelly, also on internal overheating (NTC on the Gen3, chip temperature on the Gen4).
- **MQTT on custom topics**, with broker, port, credentials, TLS and prefix configurable **at runtime** from the web UI.
- **Built-in MQTT server** for houses without a broker: switched on on **one** thermostat, it accepts the Ecowitt gateway and the other thermostats (up to 16 clients), so a multi-zone system works without a Raspberry Pi; see [Built-in MQTT server](#built-in-mqtt-server-multi-zone).
- **Inverted relay** (*Relay inverted*): the contact opens instead of closing on demand, for normally open zone valves; see [Inverted relay](#inverted-relay).
- **Settings backup** to a JSON file and restore from the web UI, weekly schedule and the three control profiles included; also to copy the configuration to a new thermostat. See [Settings backup](#settings-backup).
- **Home Assistant** through the native ESPHome API, independent of the custom MQTT topics.
- **OpenTherm boiler simulator** for the bench: a second ESP32 answers the thermostat like a modulating boiler, with faults and missing readings on command; see [OpenTherm boiler simulator](#opentherm-boiler-simulator-bench-test).

## Project structure

```
├── smart-thermostat.yaml        ESP32-S3 project
├── thermostat-m5.yaml           M5Stack AtomS3 Lite project
├── thermostat-shelly1g3.yaml    Shelly 1 Gen3 project (MQTT / Ecowitt only)
├── thermostat-shelly1g4.yaml    Shelly 1 Gen4 project (MQTT / Ecowitt only)
├── opentherm-boiler-sim.yaml    OpenTherm boiler simulator (bench tool, M5Stack AtomS3 Lite)
├── secrets.yaml.example         template of secrets.yaml (API keys, one per project)
├── components/tstat/            local component of the thermostats (loaded by external_components)
│   ├── __init__.py              enables the ESP-IDF MQTT client and the TLS options in the build
│   ├── tstat_core.h             control logic (sources, hysteresis, PID, auto-tune, OpenTherm, LED)
│   ├── tstat_mqtt.h             MQTT bridge configurable at runtime (esp-mqtt)
│   ├── tstat_http.h             HTTP receiver of the Ecowitt data (ESP-IDF server on its own port)
│   ├── tstat_broker.h           built-in MQTT server (MQTT 3.1 / 3.1.1 / 5 broker on lwIP sockets)
│   ├── tstat_clock.h            clock: SNTP with configurable server, time zone, time from the Ecowitt gateway
│   └── tstat_mqtt_ca.h          custom CA for "TLS (custom CA)"
├── components/otsim/            boiler simulator: boiler side of the OpenTherm protocol and thermal model
├── www/app.js, www/app.css      shared web UI (embedded in the firmware as /0.js and /0.css)
├── hardware/opentherm-adapter-shelly1/  OpenTherm adapter board for the Shelly 1 Gen3 / Gen4, v1.0 and v2.0 with Grove (KiCad, Gerbers, JLCPCB files)
├── docs/img/                    images of this document
├── tests/                       simulations and tests used for the verification (not needed to build)
├── tools/make_ita.py            builds the Italian version (texts in tools/i18n_it.py)
├── tools/set_github.py          puts the GitHub account and repository name in the links
├── tools/shelly1g4-probe.yaml   probe firmware used to map the pins of the Shelly 1 Gen4
├── .github/                     automatic tests (GitHub Actions) and issue forms
└── LICENSE                      MIT license
```

The four thermostat YAML files differ only in the hardware (the Shellys also have the SW input, a single LED instead of the RGB one, the ENV III only through the OpenTherm adapter v2.0, and a thermal protection on the NTC of the Gen3 or on the chip temperature of the Gen4): a change to `components/` or `www/` applies to all of them (rebuild the firmwares). The web UI shows only the fields of the entities present on the device. The **Italian version** is generated from this one with `python3 tools/make_ita.py` (it creates `../thermostat-esphome-ita`): the script translates the interface, the entity names, the options and the status texts, and reports every English text it no longer finds, so the two versions stay aligned.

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

ENV III Grove cable: yellow = SDA, white = SCL, red = VCC, black = GND. On the AtomS3 Lite the Grove connector is all you need. On the ESP32-S3 board, power the module from the 3V3 pin, so the I²C lines never see 5 V. On the Shelly it plugs into the Grove connector of the OpenTherm adapter v2.0 (see [ENV III on the Shelly](#env-iii-on-the-shelly-adapter-v20)).

If red and green of the LED look swapped, change `status_led_channel_colors` (default `GRB`, alternative `RGB`).

## Building and first flash

1. Copy the whole folder into the ESPHome configuration directory (dashboard or CLI), and create `secrets.yaml` by copying `secrets.yaml.example`, with a new key for each project (the command to generate it is written in the file). Never publish `secrets.yaml`: it is excluded by `.gitignore`.
2. First flash over USB: `esphome run smart-thermostat.yaml` or `esphome run thermostat-m5.yaml` (for the Shelly see [Shelly 1 Gen3 version](#shelly-1-gen3-version) and [Shelly 1 Gen4 version](#shelly-1-gen4-version)). On the ESP32-S3 board, if the port is not seen, hold BOOT while plugging in the cable; on the AtomS3 Lite hold the side reset button for about 2 seconds (an internal green LED lights up).
3. Later updates: OTA from the dashboard/CLI, encrypted with the same key as the project's API (`ota: encryption:`). Without that key, the upload from the web UI (step 4) and USB flashing remain.
4. Or from the web UI: *Settings → Firmware update*. The file comes from the ESPHome dashboard with *Install → Manual download → OTA format* (`.ota.bin`, not the *factory* image); from the command line, `esphome upload <file>.yaml --ota-platform web_server`. During the update the relay is OFF; the settings are kept; at the end the page reloads by itself when the device answers again.
   The version of the firmware (e.g. `1.12.0`) is shown in *Settings → System → Firmware*, followed by the ESPHome version used to build it, in the *Firmware version* entity of Home Assistant and in the `firmware` key of `<prefix>/config`.
   **Security**: the web upload is not covered by the encryption of the native OTA, so anyone on the LAN can upload a firmware. On an untrusted network, enable `auth:` under `web_server:` (user and password for the whole web UI) or remove `- platform: web_server` under `ota:`. For the same reason ESPHome may show an informative warning while building.

The device name gets the MAC suffix (`smart-thermostat-a1b2c3`, `thermostat-m5-d4e5f6`), useful with several thermostats. In Home Assistant each project asks for its own key: `api_encryption_key` for Smart Thermostat, `api_encryption_key_m5` for Thermostat-M5, `api_encryption_key_shelly` for Thermostat-Shelly1G3 and Thermostat-Shelly1G4 (if you use your own `secrets.yaml`, add this key).

## First setup

1. At power-on the LED is **red** (on the Shelly it blinks once per second): the thermostat opens an open hotspot `smart-thermostat-xxxxxx`.
2. Connect to the hotspot: the captive portal opens (otherwise open `http://192.168.4.1`). Choose the network and type the password.
3. Once connected the hotspot switches off and the LED turns **green** (PID) or **cyan** (hysteresis). The web UI is at `http://smart-thermostat-xxxxxx.local` or at the assigned IP address.
4. After a reset the thermostat starts **off**: switch it on with the *Thermostat* button of the Home page.

If the saved network cannot be reached for 90 s, the hotspot comes back (so that the network can be changed) and the device keeps trying to connect. Temperature control keeps working without WiFi.

## Power consumption and self-heating

The firmware runs the CPU at full speed (ESPHome default) and the WiFi always on (`power_save_mode: none`): the board dissipates about 0.5 W. For correct readings:
- keep the ENV III outside the enclosure of the board, or anyway away from board, power supply and relay (the relay coil dissipates too);
- after at least one hour of operation compare with a reference thermometer and correct with *SHT3x temperature offset*.

To reduce consumption and heat you can add `cpu_frequency: 160MHz` under `esp32:` and `power_save_mode: light` under `wifi:`.

## Atmospheric pressure

The QMP6988 measures the **absolute** pressure, i.e. the real one at the installation altitude. Weather reports and many stations (for instance the relative value of the Ecowitt) give instead the pressure **reduced to sea level**, higher by about 1 hPa every 8 m of altitude. To get comparable values:

1. set *Altitude* to the altitude of the installation;
2. switch on *Sea-level pressure: ENV III* to reduce the pressure of the local sensor;
3. switch on *Sea-level pressure: MQTT JSON* only if the external sensor sends the absolute pressure; leave it off if it already sends the sea-level one.

With the **Ecowitt** source no reduction is needed: the gateway sends both values and *Ecowitt pressure* chooses which one to use (*Relative* = `baromrelin`, already at sea level according to the gateway calibration; *Absolute* = `baromabsin`).

The value in use and where it comes from are shown in the *Pressure* tile of the Home page and in *Settings → Live readings → Pressure in use* (entity *Pressure source*: for example `Ecowitt, relative`, `MQTT, sea level (639 m)`, `ENV III, absolute`). With a *Sea-level* switch on but *Altitude* = 0 m the reduction changes nothing: the web UI says so and *Pressure source* shows `altitude 0 m: not reduced`. If the remote source sends no pressure, the ENV III one is used, with its *Sea-level pressure: ENV III* switch. Changing the Ecowitt *Relative / Absolute* setting takes effect at once, without waiting for the next message of the gateway.

The reduction uses the international standard atmosphere: p₀ = p · (1 − 0.0065·h / 288.15)^−5.25588. It depends only on the altitude, not on the measured temperature, which in a thermostat is the indoor one. The direct sensor values (*Live readings*, entities *QMP6988 pressure* and *MQTT sensor pressure*) always stay as measured, without corrections.

## Ecowitt

The gateway sends the data with the *Ecowitt* protocol of the **Customized** section: **not JSON**, but a `key=value&key=value…` string in imperial units, over HTTP POST or, on recent models, over MQTT. Example (GW3000):

```
stationtype=GW3000A_V1.2.5&…&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&…&temp1f=45.86&humidity1=69&…&model=GW3000A&interval=0
```

Setup in the thermostat (*Settings → Temperature source*):
1. *Temperature source* = **Ecowitt**;
2. *Ecowitt temperature sensor*: **Gateway** (`tempinf`/`humidityin`, internal sensor of the gateway), **External CH1…CH8** (`temp1f`…`temp8f` / `humidity1`…`humidity8`, WN31/WH31 sensors), **Outdoor array** (`tempf`/`humidity`, outdoor station);
3. *Ecowitt pressure*: **Relative** (`baromrelin`) or **Absolute** (`baromabsin`);
4. how the data arrives, either:
   - **HTTP, no broker** (recommended if you do not already have MQTT): *HTTP receiver* on (default) and *HTTP port* (default 8080; port 80 belongs to the web UI). In the web UI of the gateway, *Weather Services → Customized* (in the WS View app: *DIY Upload Servers → Customized*): **Enable**, *Protocol Type Same As* **Ecowitt**, *Server IP / Hostname* = IP of the thermostat, any *Path* (e.g. `/data/report/`), *Port* = the port of the thermostat, *Upload Interval* shorter than the *Remote sensor timeout* (e.g. 60 s with the default timeout of 120 s). The web UI of the thermostat shows these values ready to copy, and the state of the receiver (entity *Ecowitt HTTP status*). Opening `http://<thermostat IP>:8080/` in a browser shows a small JSON page with the number of messages received;
   - **MQTT**: *Ecowitt topic* = the topic set in the MQTT settings of the gateway (wildcards `+` and `#` allowed).

   On the GW3000 (and the other recent models) Ecowitt HTTP, Wunderground and MQTT are alternatives of the **same** *Customized* section: the gateway uses one **or** the other. The same slot is also used by the Ecowitt integration of Home Assistant. With several thermostats reading the same gateway you therefore need MQTT (one sender, many readers); with a single thermostat HTTP is enough. If the house has no broker, one of the thermostats can be it: see [Built-in MQTT server](#built-in-mqtt-server-multi-zone), which also forwards to the others the data of gateways that send only over HTTP.

The *Upload Interval* of the gateway must be shorter than the *Remote sensor timeout* (default 120 s), otherwise the data expires between two uploads.

Conversions: °C = (°F − 32) · 5/9; hPa = inHg · 33.8639 (the Ecowitt pressure is in **inches of mercury**, not mmHg: 30.059 inHg = 1017.9 hPa). With the example payload: gateway 23.70 °C, CH1 7.70 °C, relative 1017.9 hPa, absolute 943.1 hPa (the difference corresponds to about 640 m of altitude). The received values are shown in *Live readings* and in the diagnostic entities *Ecowitt temperature / humidity / pressure*. The chosen channel must be present in the message: if it is missing (sensor not paired, or flat battery) the value is treated as absent and the timeout applies; the log shows a warning every 5 minutes.

The format is the same for all gateways and consoles: it is the Ecowitt protocol, with the same keys and units on every model. Only the fields present change (paired sensors, `PASSKEY` at the beginning on some firmwares, diagnostic fields such as `heap` or `runtime`), and they are ignored. **Native** MQTT, however, is not available on every model: it is on recent gateways (GW1200, GW2000, GW3000) with an updated firmware. Older models (e.g. GW1000, GW1100) can only send over HTTP, which the thermostat now receives directly. The parser also accepts JSON payloads on the same topic as the MQTT sensor, so the two sources can coexist.

## Weekly schedule

*Settings → Schedule and clock → Setpoint mode*:
- **Manual**: the setpoint is set by hand (dial, Home Assistant, MQTT);
- **Schedule**: the setpoint follows the program of the **Schedule** page. A change by hand lasts until the next change of value in the program (the Home page shows *Override … until …*), then the program resumes.

![Schedule page](docs/img/schedule.png)

**Schedule** page: the arrows at the top choose the day (it starts from today); tick the hours, type the temperature and press **OK**, which loads it into all the ticked hours. *All* / *None* tick or clear every hour; *Copy this day to* copies the day to Mon–Fri, Saturday and Sunday, every day, or a single day. The *Week overview* shows the week in colors; a click on a row opens that day. Each hour runs from hh:00 to hh:59; values are limited to the setpoint range (5–35 °C). Initial program: 17 °C at night, 20 °C from 06 (Saturday and Sunday from 07) to 23.

The schedule needs the time:
- **NTP server**: `pool.ntp.org` by default; better the home router if it is an NTP server (e.g. OPNsense);
- **Time zone**: POSIX string with the daylight saving rules; for Italy `CET-1CEST,M3.5.0,M10.5.0/3` (default, also editable in `substitutions: default_time_zone`);
- without NTP, the time comes from the `dateutc` field that the Ecowitt gateway sends with every upload (HTTP or MQTT).

Until the time is known the setpoint stays as set (*Clock not synchronized*). During the PID auto-tune the program is paused, because a setpoint change would stop the test; it resumes at the end. Entities for Home Assistant: *Setpoint mode*, *Schedule status*, *Schedule setpoint*, *Schedule Monday … Sunday* (text of 24 values, hours 00…23), *Time status*, *Device time*.

## Shelly 1 Gen3 version

**Verified parameters**: the Shelly 1 Gen3 uses the **ESP-Shelly-C38F module, i.e. an ESP32-C3** (single RISC-V core at 160 MHz, 8 MB flash), not an ESP32-C6: the C6 is used by the Gen4, which has the same header but different GPIOs and its own file, see [Shelly 1 Gen4 version](#shelly-1-gen4-version). This configuration therefore applies only to the Gen3. The pins are correct: relay GPIO5, SW input GPIO10, button GPIO4 (active low). There is also the internal NTC on GPIO3 (10 kΩ, B 3350), used for the thermal protection. The red LED is on GPIO19, on when low: it shows the state with the blink patterns of [Status LED (Shelly)](#status-led-shelly).

7-pin header on the back (verified with probe firmwares, driving and reading each pin):

| Pin | Label | GPIO |
|---|---|---|
| 1 | ESP_DBG_UART | GPIO6 |
| 2 | U0TXD | GPIO21 (Grove SDA on the adapter v2.0) |
| 3 | U0RXD | GPIO20 |
| 4 | +3.3_ESP | 3.3 V supply |
| 5 | RESET | EN |
| 6 | GPIO0 | GPIO9 (boot pin of the C3: to GND at power-on = download mode; Grove SCL on the adapter v2.0) |
| 7 | GND | ground |

The header is **not isolated from the mains**: the ground of the electronics is the L (⊥) terminal, which with AC power is the live wire. Use it only with the Shelly powered from DC by an isolated (SELV) supply and the mains disconnected: 12 V⎓ between +12V and L (⊥), or 24–48 V⎓ between N (+) and L (⊥), as printed on the case.

The OpenTherm adapter uses pins 1 (output, GPIO6), 3 (input, GPIO20), 4 (3.3 V) and 7 (GND); see [OpenTherm](#opentherm-modulating-boilers). Pin 3 is also the serial receive line, so the firmware does not write the log to the serial port (`logger: baud_rate: 0`): read the log from the web UI, from Home Assistant or with `esphome logs` over the network. Flashing from the header still works with the adapter **disconnected**: the boot pin (6) to GND at power-on starts the bootloader of the C3, which uses pins 2 and 3 whatever the firmware.

### ENV III on the Shelly (adapter v2.0)

Version 2.0 of the [OpenTherm adapter](hardware/opentherm-adapter-shelly1/) has a **Grove connector** wired to header pins 2 (SDA), 6 (SCL), 4 (3.3 V) and 7 (GND): the M5Stack ENV III plugs in with its own cable. Both Shelly firmwares include it (I²C on GPIO21 and GPIO9 on the Gen3, GPIO16 and GPIO9 on the Gen4), with no changes to the YAML.

- As soon as the sensor delivers data, *ENV III (SHT30 + QMP6988)* appears among the options of *Settings → Temperature source*, together with its offsets and the *Sea-level pressure: ENV III* switch. With MQTT or Ecowitt selected, it is also the backup sensor when the remote data stops arriving, as on the other versions.
- **Only with the Shelly powered at 12 V DC SELV.** The Grove connector, the cable and the sensor are at the potential of the header, which with mains power is live: never use them on a Shelly powered from the mains.
- Without a sensor connected nothing changes: the option stays hidden, and the log shows at start-up that no I²C device was found and that the SHT3x and QMP6988 are marked as failed. This is harmless.
- GPIO9 is the boot pin: the pull-ups of the ENV III keep it high, as a normal start needs. A Grove module that pulled SCL low at power-on would stop the Shelly from starting.
- Other 3.3 V I²C Grove modules can be added to the YAML, on the `bus_i2c` bus.
- The adapter v1.0 has no Grove connector (pins 2 and 6 are not connected).

**Safety**: the Shelly is powered directly from the mains and its electronics (header included) are **not isolated from the 230 V**. So the ENV III must never be connected to a Shelly powered from the mains: it can be used only on the Grove connector of the OpenTherm adapter v2.0, with the Shelly powered from 12 V DC SELV (see [ENV III on the Shelly](#env-iii-on-the-shelly-adapter-v20)). Flash it **only** from the 1.27 mm serial header (3.3 V, GND, TX, RX and the boot pin to GND at power-on; pinout in the ESPHome devices database and in the Shelly knowledge base) with the device **disconnected from the mains** and powered by the 3.3 V USB-serial adapter. Never connect a PC or an adapter while the mains is wired to L and N; after the first flash, updates go over the air. It is wise to back up the original firmware first (`esptool.py --chip esp32c3 read_flash 0 0x800000 shelly1g3-backup.bin`).

**Do not damage the header**: inside the Shelly the header is a 1.27 mm female socket made for the 0.4 mm square pins of a standard 1.27 mm pin header. Flash it with such a header (or a ready-made 1.27 mm cable), **never with solid wires or needles**: the 0.5 mm conductors of a network cable, often suggested for this, spread the contacts for good. Afterwards a 0.4 mm pin no longer holds, and the OpenTherm adapter or the Shelly Add-on will not make reliable contact. This happened on the two Shelly devices used to develop this project.

First flash: `esphome run thermostat-shelly1g3.yaml`, choosing the serial port. The hotspot is called `thermostat-shelly1g3-xxxxxx`.

Differences from the other versions:
- *Temperature source*: **MQTT (JSON)** and **Ecowitt**, plus the **ENV III** when it is connected to the [adapter v2.0](#env-iii-on-the-shelly-adapter-v20). Without data within the timeout the relay goes OFF, unless the ENV III is delivering data. With the HTTP receiver, the Shelly and the Ecowitt gateway are all you need: no broker and no home automation server.
- **SW input** (*Switch input mode*): *Disabled*, *On/off switch* (closed = thermostat on, open = off) or *Push button (toggle)* (each press switches on/off). The input acts on changes of state, so the web UI and Home Assistant can always change the state until the next change. The state read is shown in *Settings → Input and protection → Switch input* even with the input *Disabled*. The switch goes between SW and the L (⊥) terminal, as printed on the case: with AC power that is the live wire, with DC the ground. With AC power the SW input gives one pulse per half-wave: the filter treats it as closed at the first pulse and as open after 100 ms without pulses (with DC it works as a debounce). If the input looks inverted, set `switch_input_inverted: "true"`.
- **Thermal protection**: entities *Device temperature* (internal NTC) and *Overheat*. Above 75 °C the relay is forced OFF (state *Overheat protection*, banner in the web UI, MQTT event `{"event":"overheat","state":"ON",...}`); it goes back to normal below 65 °C. The thresholds are `overheat_trip_c` / `overheat_reset_c`. The NTC calibration is approximate (values from the ESPHome database).
- **Red LED** with a different blink pattern for each state, see [Status LED (Shelly)](#status-led-shelly); it can be switched off with *Status LED*.
- The relay of the Shelly 1 Gen3 is a **dry contact** (terminals O and I): suitable for the "room thermostat" contact of boilers and heat pumps. Respect the rating printed on the device.

## Shelly 1 Gen4 version

The Shelly 1 Gen4 uses the **ESP-Shelly-C68F module, i.e. an ESP32-C6** (single RISC-V core at 160 MHz, 8 MB flash) and has its own file, `thermostat-shelly1g4.yaml`. Everything in the [Shelly 1 Gen3 version](#shelly-1-gen3-version) section applies, except the chip, the pins and the thermal protection. The pins were measured on the device with a probe firmware written for the purpose (`tools/shelly1g4-probe.yaml`: it opens its own hotspot and accepts new firmware from its web page, so the header wires are needed only for the first flash): relay GPIO5, SW input GPIO10, button GPIO4 (active low), LED GPIO15 (on when low). GPIO4, GPIO5 and GPIO15 are strapping pins of the C6; the Shelly design uses them, so the ESPHome warnings about them are switched off in the file.

7-pin header on the back, same physical layout as on the Gen3 (verified with the probe firmware, reading each pin):

| Pin | Function | GPIO |
|---|---|---|
| 1 | OpenTherm output (→ adapter IN) | GPIO18 |
| 2 | U0TXD, Grove SDA (adapter v2.0) | GPIO16 |
| 3 | U0RXD, OpenTherm input (← adapter OUT) | GPIO17 |
| 4 | +3.3 V supply | — |
| 5 | RESET | EN |
| 6 | boot pin, Grove SCL (adapter v2.0) | GPIO9 (to GND at power-on = download mode) |
| 7 | GND | ground |

Differences from the Gen3:
- **Thermal protection** on the temperature sensor inside the ESP32-C6 instead of an NTC: entity *Device temperature*. The chip runs about 20 °C above the air around it (about 42 °C on the bench at rest), so the thresholds are higher: relay forced OFF at 85 °C, back to normal below 75 °C (`overheat_trip_c` / `overheat_reset_c`).
- **Flashing**: same rules and same safety as the Gen3 (header not isolated from the mains, flash only with the mains disconnected). Backup of the original firmware: `esptool.py --chip esp32c6 read_flash 0 0x800000 shelly1g4-backup.bin`. First flash: `esphome run thermostat-shelly1g4.yaml`, or the *Factory format* image from the ESPHome dashboard; the hotspot is called `thermostat-shelly1g4-xxxxxx`. The API key is `api_encryption_key_shelly`, the same as the Gen3.
- **OpenTherm**: header pins 1 (output, GPIO18) and 3 (input, GPIO17); as on the Gen3, pin 3 is also the serial receive line, so the log is read over the network. The [adapter board](hardware/opentherm-adapter-shelly1/) of this project fits both the Gen3 and the Gen4; on the v2.0 the ENV III uses pins 2 (GPIO16) and 6 (GPIO9), see [ENV III on the Shelly](#env-iii-on-the-shelly-adapter-v20).

## Logs and flash wear

Logs are never written to the flash: they go only to the USB port, to the web UI (*Settings → Logs*, kept in the browser) and to the Home Assistant/ESPHome logs while someone opens them. The flash (NVS partition) holds only the settings and the WiFi credentials: ESPHome saves them at most once a minute (`preferences: flash_write_interval`, default 1 min), only if they changed, and NVS spreads the writes over several sectors. Sensor readings, relay state, LED and the values published on MQTT stay in RAM.

## Control logic

- **Hysteresis** (total band H centred on the setpoint): heating relay ON at `setpoint − H/2`, OFF at `setpoint + H/2`; the opposite in cooling.
- **PID**: output 0–100 % applied as a fraction of the *PID cycle time* (default 10 min). Units as in the ESPHome PID climate: Kp [1/°C], Ki [1/(°C·s)], Kd [s/°C]. Derivative on the measurement with filter, anti-windup.
- **Auto-tune**: from the Settings page → *Start auto-tune*. The relay is switched around the current setpoint until the oscillation is stable, then Kp/Ki/Kd are saved and the algorithm switches to PID. In a typical room it takes a few hours; it stops if the setpoint, mode or profile change, if the thermostat is switched off, or on a sensor fault.
  Options (Settings → PID → *Auto-tune*, entities *Autotune …* in Home Assistant):
  - *Measured cycles* (1–5, default 3): oscillation cycles averaged for the result; one more cycle runs first, to settle, and is discarded. More cycles give a more precise result but a longer test. If the oscillation stays irregular, the result is accepted anyway after 2 × cycles + 4 cycles.
  - *Max rise time* / *Max fall time* (1–24 h, default 4 h): maximum wait for the temperature to rise above setpoint + band (heating: relay ON) or fall below setpoint − band (relay OFF). If a limit is exceeded the test fails and the message says which one. There is no overall limit: the duration comes from the cycles and the real times of the system. Very slow systems (storage tanks, floor heating, well insulated houses) need longer limits; better to widen the band a little than to use a single cycle.
- **Minimum on / off time** (default 60 s): protection from short cycles (boilers, compressors). It applies at the first start too; it does not hold the relay on a fault.
- **Fail-safe**: without a valid temperature (neither from the remote source nor from the ENV III) the relay and the MQTT output are OFF, the LED is purple and the *Sensor fault* entity is on. The relay is also OFF during OTA, reset and, on the Shelly, during the thermal protection.

## Control profiles

The same thermostat can drive very different systems, for example a heat pump through MQTT and a boiler with the relay. *Settings → Thermostat → Control profile* (entity *Control profile*, MQTT key `profile`) chooses among three profiles; each one keeps:

- algorithm, hysteresis, minimum ON/OFF times;
- Kp, Ki, Kd and PID cycle;
- auto-tune options (rule, band, cycles, maximum waits);
- **output** (*Output*): **Relay** (only the relay contact), **MQTT** (only the `<prefix>/relay` topic, the relay stays open), **Relay + MQTT**, or **OpenTherm** (flow temperature to a modulating boiler, the relay stays open; see [OpenTherm](#opentherm-modulating-boilers)).

The web UI fields and the Home Assistant entities always show the active profile. Choosing a profile loads its values; every change, auto-tune result included, is saved in the active profile. Changing profile resets the PID and stops a running auto-tune. Setpoint, weekly schedule, temperature source and everything else are shared by the three profiles. To prepare a profile without driving the system, choose it with the thermostat off.

Factory values:

| | Heat pump | Boiler | Custom |
|---|---|---|---|
| Output | MQTT | Relay | Relay + MQTT |
| Algorithm, hysteresis | hysteresis 0.3 °C | hysteresis 0.5 °C | hysteresis 0.5 °C |
| Minimum ON / OFF | 15 min / 15 min | 60 s / 60 s | 60 s / 60 s |
| PID cycle | 30 min | 10 min | 10 min |
| Auto-tune | 2 cycles, waits 8 h / 8 h | 3 cycles, waits 4 h / 4 h | 3 cycles, waits 4 h / 4 h |

Kp 0.5 / Ki 0.0005 / Kd 0 and the Tyreus-Luyben rule with a 0.2 °C band for all. **After an update from an earlier version** the active profile is *Custom*, with the settings already present and the relay + MQTT output: the thermostat works exactly as before, until another profile is chosen.

With the *Relay* output the `<prefix>/relay` topic stays `OFF`: the `relay` field (topic, `state` and event) always means the MQTT output, i.e. the command for Node-RED. `<prefix>/state` also contains `relay_output` (relay contact), `demand` (request of the controller, whatever the output), `profile` and `output`; `<prefix>/profile` publishes them at every change. In Home Assistant *Relay* is the contact, *Output active* the request of the controller.

From Node-RED, `{"profile":"boiler"}` on `<prefix>/set` is enough. In a message with several keys, `profile` and `setpoint_max` are applied first: the other values of the same message therefore go into the given profile, for example `{"profile":"heat_pump","hysteresis":0.4}`.

## Inverted relay

*Settings → Thermostat → Inverted relay* (entity *Relay inverted*, MQTT key `relay_inverted`) inverts the logic of the contact:

- **off** (default): the contact closes when there is a heating / cooling request;
- **on**: the contact opens on request and stays closed without request. Use it for **normally open** zone valves (they close when powered) or for wiring on the normally closed contact.

The setting applies to all profiles and to every shutdown by the firmware: sensor fault, start-up, OTA update and restart leave the output in the "no request" state (with the inverted relay, coil energized). Only a power cut always de-energizes the relay; on the Shelly the thermal protection releases the coil in any case. *Relay*, *Output active*, the `relay` topic and the web UI always show the **request**, not the position of the contact. The `relay_inverted` substitution in the YAML is something else: it is for active-low relay modules and is chosen at build time; the two inversions add up.

**Setpoint maximum** (*Settings → Thermostat*, key `setpoint_max`, default 35 °C, up to 90 °C) is the upper limit of the setpoint and of the weekly schedule: higher values of the program are limited. Raising it, the thermostat can control a water temperature, for example that of a storage tank read from MQTT. A house can use several thermostats, each with its own source and profile; the *Cooling* mode switches the output on above the setpoint, useful for instance for a circulator that must start when the water is hot.

## OpenTherm (modulating boilers)

**OpenTherm** is a standard protocol, managed by the OpenTherm Association and **independent of the brand**: thermostat (master) and boiler (slave) exchange a message about once per second over **two wires without polarity**, the same ones that power the boiler side of the adapter. With the relay the boiler can only switch on and off, at the flow temperature set on the boiler; with OpenTherm the thermostat asks it for **the flow temperature** needed at that moment and the boiler modulates the flame. The result: fewer starts, cooler flow water and, with condensing boilers, a better efficiency. ON/OFF systems (heat pump with a contact, zone valves, boilers without OpenTherm) keep using the relay.

**Compatibility**: the boiler must have the OpenTherm interface (terminals marked *OT* or *OpenTherm* in the manual). Not all modulating boilers have it: several brands use their own bus, for example many Ariston, Chaffoteaux and Elco models (BridgeNet / BUS), Vaillant (eBUS), Bosch, Buderus and Junkers (EMS); with them OpenTherm does not work, or needs an OpenTherm interface sold by the manufacturer. The basic messages (flow temperature, heating enable, status, flame, fault) are mandatory for every OpenTherm boiler; the optional readings (return temperature, modulation) are missing on some boilers, and the related fields stay empty.

### Adapter and wiring

You need an OpenTherm adapter, for example the *OpenTherm Adapter* by Ihor Melnyk (two PC817 optocouplers: the boiler side is powered by the OpenTherm line, the thermostat side by the 3.3 V of the board) or a compatible one.

For the **Shelly 1 Gen3 and Gen4** this project has its own adapter board with the same circuit (v1.0 34 × 28.5 mm, v2.0 36.5 × 32 mm): it plugs straight into the 7-pin header and has a screw terminal for the two OpenTherm wires. KiCad files, Gerbers and the files for an assembled order at JLCPCB are in [`hardware/opentherm-adapter-shelly1`](hardware/opentherm-adapter-shelly1/). Version 1.0 works on the bench and has not yet been tested with a real boiler; version 2.0 adds a Grove connector for the ENV III and other I²C modules (boards in production, December 2026).

| Adapter | Thermostat |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| IN | OpenTherm output (`opentherm_out_pin`) |
| OUT | OpenTherm input (`opentherm_in_pin`) |
| OT (2 wires) | OpenTherm terminals of the boiler, any polarity |

The connections are **crossed**: adapter OUT to the input of the thermostat, IN to the output. The pins of each board are in the [wiring](#wiring-editable-in-substitutions) table; on the Shelly they are pins 1 (output), 3 (input), 4 (3.3 V) and 7 (GND) of the header.

**Safety**:
- the OpenTherm terminals of the boiler are low voltage, but on some boilers (mostly old ones) the room thermostat terminal carries 230 V: connect the adapter **only** to the OpenTherm terminals given in the manual;
- **Shelly**: with AC power the header is at mains voltage (see [Shelly 1 Gen3 version](#shelly-1-gen3-version)). With the OpenTherm adapter the Shelly must be powered **from DC only**, by an isolated (SELV) supply: 12 V⎓ between +12V and L (⊥), or 24–48 V⎓ between N (+) and L (⊥). The optocouplers and the circuit board of the adapter are not a barrier designed for the mains, and the wires to the boiler must never be at live potential.

### How it works

1. *Settings → Thermostat → Output* = **OpenTherm** in the profile that drives the boiler (for example *Boiler*). The algorithm switches to **PID** and stays there as long as the output is OpenTherm (if *Hysteresis* is chosen, the selector goes back to PID within a second).
2. *Flow temperature minimum* / *maximum* (*Settings → Thermostat*, keys `flow_min` / `flow_max`, default 30 / 60 °C, shared by the three profiles): PID output 0 % = minimum, 100 % = maximum, in 0.1 °C steps. As a reference: about 40 °C maximum for floor heating (in any case within the limit of the screed), 60–70 °C for radiators. The limit set on the boiler applies as well.
3. Without heating demand (PID output below 0.2 %; it restarts above 1 %) the thermostat sends a flow setpoint of **0** and disables heating: the boiler stops. The same with the thermostat off, sensor fault, firmware update, reset, thermal protection (Shelly) and in *Cooling* mode: OpenTherm drives **heating only** (the web UI shows a warning).
4. The *Minimum on / off time* of the profile applies here too, to the heating enable; the *PID cycle time* is not used.
5. **Auto-tune**: the relay test switches the boiler on at the maximum flow temperature and off, then computes Kp / Ki / Kd. The parameters depend on the minimum–maximum range: if it is changed a lot, repeat the auto-tune.
6. **Domestic hot water**: stays managed by the boiler with its own settings (the thermostat always leaves it enabled).
7. The relay stays open and the `<prefix>/relay` topic stays `OFF`; *Output active* and `demand` show the heating request.

Without an adapter, or with another output, the component keeps polling the line without an answer: no effect on the rest of the thermostat, and the log of the component is limited to errors (`logs: opentherm: ERROR`). A reading the boiler does not support (answer *Unknown-DataId* or *Data-Invalid*) is not published, so its field stays empty instead of showing a meaningless value. If the boiler stops answering for 30 s, flow, return, modulation, flame and fault become unknown (empty in the web UI, `unknown` in Home Assistant, `null` on MQTT) until it answers again, so old values are never shown as current.

### Status and readings

*Settings → OpenTherm boiler* (shown with the OpenTherm output) and the Home Assistant entities:

| Entity | Content |
|---|---|
| *OpenTherm status* | `Not used`, `Boiler connected, not used by the control profile`, `Waiting for the boiler` (first minute after start), `No response from the boiler` (no answer for 30 s), `Boiler fault`, `Connected, flame on` / `Connected, flame off` |
| *Flow setpoint* | flow temperature requested by the thermostat (0 = heating off) |
| *Boiler flow temperature* / *Boiler return temperature* | flow and return measured by the boiler |
| *Boiler modulation* | modulation level of the flame (%) |
| *Boiler flame*, *Boiler heating*, *Boiler hot water*, *Boiler fault* | burner state, heating and hot water in progress, fault reported by the boiler |

The Home page shows the flow temperature in the *Output* tile (`OpenTherm · flow 44.5 °C · flame on`) and a warning if the boiler does not answer or reports a fault; with a boiler fault the LED of the Shelly blinks fast.

MQTT: `<prefix>/state` contains the fields `opentherm` (`unused` / `connected_unused` / `waiting` / `no_response` / `fault` / `ok`), `flow_setpoint`, `boiler_temperature`, `boiler_return`, `boiler_modulation`, `boiler_flame`, `boiler_fault`; the same go on `<prefix>/opentherm` at every change; `flow_setpoint` also in the `relay` event. Commands: `{"output":"opentherm"}`, `{"flow_min":30,"flow_max":55}`.

## OpenTherm boiler simulator (bench test)

To test the OpenTherm output without a boiler, `opentherm-boiler-sim.yaml` turns a second ESP32 into a **simulated OpenTherm boiler**: it answers the thermostat like a modulating boiler and shows every request in its web page and log. It is set up for an **M5Stack AtomS3 Lite**; with another ESP32 board, change the pins in `substitutions` and the board under `esp32:`. It needs no `secrets.yaml`: the WiFi is set from its hotspot, as for the thermostats.

Direct GPIO-to-GPIO connection, **no adapters** (both boards work at 3.3 V), with a 1 kΩ resistor in series on each wire:

| Thermostat | | Simulator |
|---|---|---|
| OpenTherm output (`opentherm_out_pin`) | → 1 kΩ → | G7 (`in_pin`) |
| OpenTherm input (`opentherm_in_pin`) | ← 1 kΩ ← | G8 (`out_pin`) |
| GND | — | GND |

With two AtomS3 Lite: G8 of the thermostat to G7 of the simulator, G7 of the thermostat to G8 of the simulator. The resistors protect the outputs if two pins ever drive the same wire, for example during start-up or with a pin configured wrongly. On the thermostat choose the **OpenTherm** output (*Settings → Thermostat → Output*); with another output the thermostat still polls the boiler, with heating disabled.

**Shelly**: header pins 1 (output) and 3 (input), GND on pin 7. The ground of the Shelly is the L terminal, and here it is joined to the USB ground of the simulator, i.e. to the PC: the Shelly must be powered **from DC only** (12 V⎓ or 24–48 V⎓) by an isolated supply, **never from the mains**.

Logic levels: the thermostat drives its output low for the "active" state of the line and leaves it high at rest; its input instead reads high = active, low = rest. This is what the OpenTherm adapter presents, and the simulator does the same (`inverted: true` on its input).

What it simulates:
- answers to status (ID 0), flow setpoint (1), configurations (2, 3), faults (5), maximum modulation (14), modulation (17), pressure (18), flow (25), hot water (26), return (28), bounds (48, 49), hot water and maximum setpoints (56, 57) and versions (124–127); other IDs get *Unknown-DataId*, as from a real boiler;
- a modulating boiler: the flow temperature follows the setpoint with some inertia, the return stays a few degrees below, the flame modulates between 10 and 100 %. Below the minimum output (setpoint below about 41 °C) the burner switches on and off, with a 60 s pause, as real boilers do. Without messages for 10 s the boiler stops heating.

Controls of the simulator web page:

| Control | Effect |
|---|---|
| *Boiler fault* (also the front button) | lock-out: fault bit, burner off, fault code in ID 5. On the thermostat: *Boiler fault* warning; on the Shelly the LED blinks twice per second |
| *No response* | the boiler stops answering: the thermostat repeats the same request every second and after 30 s shows *No response from the boiler* |
| *Optional readings missing* | *Unknown-DataId* for return, modulation, pressure and hot water: the related fields of the thermostat become empty |
| *Hot water tap open* | hot water draw: the boiler gives priority to hot water and the thermostat shows *Boiler hot water* |
| *Response delay* | delay of the answer, 20–750 ms (default 100 ms; OpenTherm allows up to 800 ms) |
| *Water temperature at rest* | water temperature of the cold system |

The page also shows flow, return, modulation, flame, received setpoint, the enables sent by the thermostat, the last request and the last answer, the counters of messages and errors. LED: blue blinking = no messages from the thermostat; red blinking = fault; magenta = *No response*; orange = flame on for heating, yellow for hot water; green = heating requested with the flame off; dim white = talking, no request.

If the simulator shows *Only broken frames: check wiring and polarity*, edges arrive but no valid message: check the crossed wires and that the thermostat uses the OpenTherm pins of its YAML.

The simulator does not heat the room: if the room is below the setpoint, the PID output rises to 100 % and the flow setpoint goes to the maximum (60 °C by default). To see the flow setpoint modulate, set the thermostat setpoint close to the room temperature; below it, the flow setpoint goes to 0 and the burner stops.

The simulator checks protocol and logic, not the adapter: a new adapter must still be tried on the line of a real boiler.

## MQTT

Setup in *Settings → MQTT broker*: enable, address (also `host:port` or `mqtt://host`; empty with the [built-in MQTT server](#built-in-mqtt-server-multi-zone) on in this thermostat = 127.0.0.1), port, user, password (write-only), security, hostname verification, client ID, topic prefix, publish interval, *retained* messages yes/no. Changes are applied automatically after 2 s, without restarting.

Security:
- **None**: plain TCP (port 1883).
- **TLS (CA bundle)**: broker with a certificate from a public CA (Let's Encrypt, HiveMQ Cloud, …), port 8883.
- **TLS (custom CA)**: paste the PEM certificate of your own CA into `components/tstat/tstat_mqtt_ca.h` and rebuild.
- **TLS (insecure)**: encrypted but without verifying the server.

Default prefix: `thermostat/<device-name>` (shown in the web UI and in the *MQTT active prefix* entity).

**All published payloads are JSON objects** (in Node-RED a *json* node is enough, or *Output: a parsed JSON object* in the *mqtt in* node). Single-value topics use the same key and type as the matching field in `<prefix>/state`.

| Topic | Payload (example) |
|---|---|
| `<prefix>/status` | `{"status":"online"}` / `{"status":"offline"}` (last will), retained if *Retained messages* is on |
| `<prefix>/state` | all live values: `{"temperature":21.43,"humidity":45.2,"pressure":1013.2,"setpoint":21.0,"enabled":true,"mode":"heat","algorithm":"pid","relay":"ON","relay_output":"OFF","demand":"ON","profile":"heat_pump","output":"mqtt","status":"heating",...}` |
| `<prefix>/config` | all parameters (password excluded) |
| `<prefix>/temperature` | `{"temperature":21.43}` (`null` if not available) |
| `<prefix>/humidity` | `{"humidity":45.2}` |
| `<prefix>/pressure` | `{"pressure":1017.9,"pressure_sea_level":true,"pressure_source":"ecowitt_relative"}` (hPa; source: `local_absolute`, `local_sea_level`, `mqtt`, `mqtt_sea_level`, `ecowitt_relative`, `ecowitt_absolute`) |
| `<prefix>/setpoint` | `{"setpoint":21.0}` |
| `<prefix>/relay` | `{"relay":"ON"}`: MQTT output (stays `OFF` if the output of the profile is *Relay*) |
| `<prefix>/profile` | `{"profile":"heat_pump","output":"mqtt"}` (`heat_pump` / `boiler` / `custom`; `relay` / `mqtt` / `both` / `opentherm`) |
| `<prefix>/opentherm` | `{"opentherm":"ok","flow_setpoint":44.5,"boiler_temperature":43.8,"boiler_return":35.2,"boiler_modulation":37,"boiler_flame":true,"boiler_fault":false}`, see [OpenTherm](#opentherm-modulating-boilers) |
| `<prefix>/enabled` | `{"enabled":true}` |
| `<prefix>/mode` | `{"mode":"heat"}` |
| `<prefix>/algorithm` | `{"algorithm":"pid"}` |
| `<prefix>/status_text` | `{"status":"heating","status_text":"Heating"}` |
| `<prefix>/source` | `{"source":"ecowitt","source_selected":"ecowitt","fallback":false}` (`sht3x` / `mqtt` / `ecowitt`) |
| `<prefix>/fault` | `{"fault":false}` |
| `<prefix>/pid_output` | `{"pid_output":35.2}` |
| `<prefix>/schedule` | weekly schedule: `{"monday":"17.0,17.0,…,20.0",…,"sunday":"…"}` (24 values per day, hours 00…23) |
| `<prefix>/event` | events (not retained): `{"event":"relay","state":"ON","relay_output":"OFF","demand":"ON","output":"mqtt","profile":"heat_pump",...}` (`state` = MQTT output), auto-tune results, thermal protection (Shelly), acknowledgements `{"event":"set","key":"setpoint","ok":true}` |
| `<prefix>/set/<key>` or `<prefix>/<key>/set` | writes one parameter: `21.5`, `"heat"`, `{"setpoint":21.5}` or `{"value":21.5}` |
| `<prefix>/set` | several parameters in one JSON object |

With *Retained messages* on (default) every topic except `event` is retained, last will included. With it off, no message is retained: at the reconnection after switching it off, the thermostat clears from the broker the values still stored there, by sending an empty retained message on each topic (subscribed clients therefore receive an empty payload once). `<prefix>/state` is published at every change and periodically (*Publish interval*, default 30 s). Changes in quick succession (for example + / − pressed several times, or the dial dragged) give **one** publication, 1.5 s after the last change; the relay instead is published the moment it switches. The single topics (`/relay`, `/temperature`, `/setpoint`, …, `/config`, `/schedule`) are published **once per change of value**: one `/relay` message per switching. On connecting to the broker and with the `refresh` command everything is published again. Messages leave at once and in the order they are generated, from a dedicated task. If a state topic changes again while its previous message is still waiting, for example on a slow network, only the latest value is sent: `<prefix>/relay` never delivers an old state after the new one. Events (`/event`) are all sent, one by one. `<prefix>/relay` and `<prefix>/event` use **QoS 1** (delivery confirmed by the broker), as does the online/offline status; the other topics QoS 0. The state topics (`<prefix>/mode`, `<prefix>/relay`, …) are **read-only**: commands always go to `/set`, and every command gets an acknowledgement on `<prefix>/event` (`"ok":true` or `false`).

Keys accepted by `set`: `setpoint`, `setpoint_max`, `enabled`, `mode` (heat/cool), `profile` (heat_pump/boiler/custom), `output` (relay/mqtt/both/opentherm), `flow_min`, `flow_max` (°C, OpenTherm), `algorithm` (hysteresis/pid), `hysteresis`, `kp`, `ki`, `kd`, `pid_cycle_time`, `min_on_time`, `min_off_time`, `autotune` (start/stop), `autotune_rule`, `autotune_noise_band`, `autotune_max_rise`, `autotune_max_fall` (hours, 1–24), `autotune_cycles` (1–5), `sensor_source` (sht3x/mqtt/ecowitt), `sensor_topic`, `ecowitt_topic`, `ecowitt_sensor` (gateway/ch1…ch8/outdoor), `ecowitt_pressure` (relative/absolute), `ecowitt_http` (true/false), `ecowitt_http_port`, `sensor_timeout`, `sht_temp_offset`, `sht_hum_offset`, `mqtt_temp_offset`, `mqtt_hum_offset` (also used for Ecowitt), `altitude` (m), `sea_level_local`, `sea_level_mqtt` (true/false), `publish_interval`, `status_led` (true/false, also on the Shelly), `input_mode` (Shelly only: disabled/switch/button), `mqtt_enabled`, `mqtt_broker`, `mqtt_port`, `mqtt_username`, `mqtt_password`, `mqtt_client_id`, `topic_prefix`, `mqtt_security` (none/tls_bundle/tls_ca/tls_insecure), `mqtt_verify_hostname`, `mqtt_retain` (true/false), `mqtt_server` (true/false), `mqtt_server_port`, `mqtt_server_username`, `mqtt_server_password`, `relay_inverted` (true/false), `setpoint_mode` (manual/schedule), `ntp_server`, `timezone`, `schedule_monday` … `schedule_sunday` (also `schedule_mon` … `schedule_sun`: 24 comma-separated values), `refresh`, `restart`, `factory_reset` (value `CONFIRM`). The state also contains `setpoint_mode`, `schedule_setpoint` and `schedule_override`.

```bash
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set/setpoint -m '{"setpoint":21.5}'
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/mode/set -m '{"mode":"cool"}'
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"mode":"cool","algorithm":"pid"}'
# external sensor (topic set in "MQTT sensor topic")
mosquitto_pub -t home/living/sensor -m '{"temperature": 21.37, "humidity": 48.2, "pressure": 1012.8}'
# Monday program and Schedule mode
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"schedule_monday":"17,17,17,17,17,17,20,20,20,19,19,19,19,19,19,19,20.5,20.5,20.5,20.5,20.5,20.5,20,17","setpoint_mode":"schedule"}'
# Ecowitt: external sensor CH1, relative pressure
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"sensor_source":"ecowitt","ecowitt_topic":"ecowitt/gw3000","ecowitt_sensor":"ch1","ecowitt_pressure":"relative"}'
```

## Built-in MQTT server (multi-zone)

Many houses have no MQTT broker, and adding a Raspberry Pi with Mosquitto only for the thermostats is a complication nobody wants. This is why the firmware contains a small **MQTT broker**: it is switched on on **one** thermostat only (*Settings → MQTT server*), and all the other devices connect to it.

```
Ecowitt gateway ──MQTT──►  thermostat A (MQTT server + client 127.0.0.1)
                              ▲            ▲
                thermostat B ─┘            └─ thermostat C … (up to 16 clients in all)
```

Setup:

1. **Thermostat with the server**: *MQTT server* on, port (default 1883), optional user and password (empty = anonymous access). In *MQTT broker*: *MQTT enabled* on and an **empty address**: the thermostat connects to itself (127.0.0.1), with the port and the credentials of the server. Writing `127.0.0.1` or `localhost` works too.
2. **Other thermostats**: *MQTT broker* = IP of the thermostat with the server, same port, user and password of the server if set. Each one has its automatic prefix `thermostat/<device-name>`, so they do not step on each other.
3. **Ecowitt gateway with MQTT** (GW1200, GW2000, GW3000 with a recent firmware): in the MQTT section of the gateway, host = IP of the thermostat with the server, port, topic (e.g. `ecowitt/gw3000`), interval shorter than the *Remote sensor timeout*. On all thermostats: source **Ecowitt**, the same *Ecowitt topic*, and each one its own sensor (CH1…CH8).
4. **Gateway without MQTT** (GW1000, GW1100): *Customized* HTTP upload to the thermostat with the server, as described in [Ecowitt](#ecowitt). The thermostat uses the data and **republishes** it on the broker on the *Ecowitt topic* (with the wildcards replaced by `http`: `ecowitt/#` → `ecowitt/http`), so it reaches the other thermostats too.

![MQTT server card](docs/img/mqtt_server.png)

The *MQTT server* card of the web UI shows the state, the list of connected clients (entities *MQTT server status* and *MQTT server clients*) and the values to set in the other devices. Node-RED, Home Assistant or MQTT Explorer can connect to the server as well.

Good to know:

- **Fixed address**: the other thermostats and the gateway find the server through its IP address. Make a **DHCP reservation** in the router for the thermostat with the server, once, at installation time.
- **A single central point**: if the thermostat with the server switches off or restarts, the others lose the Ecowitt data. After the *Remote sensor timeout* they do what they always do: the thermostats with an ENV III switch to the local sensor, the others keep the relay off (sensor fault). When the server comes back, everyone reconnects by itself. Put the server on the thermostat with the most reliable power supply.
- **Clients**: up to 16 (`mqtt_server_max_clients` under `tstat:` in the YAML, 1 to 16); the 17th gets the "server unavailable" refusal. A client that reconnects with the same client ID takes the place of the old connection.
- **Protocol**: MQTT 3.1, 3.1.1 and 5; wildcards `+` and `#`, last will, retained messages, keepalive enforced (connection closed and last will sent after 1.5 times the keepalive without traffic). Messages are delivered with **QoS 0**; QoS 1 and 2 publications are accepted and acknowledged. Persistent sessions (clean session = 0): the server remembers the subscriptions, not the messages. No TLS, shared subscriptions or topic aliases (MQTT 5).
- **Retained messages**: kept in RAM, up to 128 topics and 24 KB; they are lost when the server restarts, but every thermostat publishes everything again when it reconnects.
- **Slow clients**: if a client does not read its messages, the server slows down the publishers instead of piling up memory. If that client's queue has not moved after 8 s, it is disconnected.
- **Security**: the server listens on the whole local network. Without a user, anyone on the LAN can read and send commands to the thermostats, as already happens with the web UI without a password. With user and password, every client must authenticate.
- Changing port, user or password restarts the server and closes all connections, which come back by themselves within a few seconds.

## Home Assistant

The device is discovered by the ESPHome integration; enter the key of the project from `secrets.yaml` (`api_encryption_key`, `api_encryption_key_m5` or `api_encryption_key_shelly`). All entities (setpoint, modes, parameters, diagnostics) are available through the native API. The ESPHome `mqtt:` component is not used: no discovery and no automatic topics that could interfere with the custom topics.

The three *Profile data* text entities (configuration, disabled by default) hold the control profiles that are not active, as one line of numbers; the [settings backup](#settings-backup) uses them, and there is no need to touch them.

## Diagnostic LED (ESP32-S3 and M5)

The LED can be switched off completely with the *Status LED* switch (Settings → System, or from Home Assistant, or with `set/status_led`). A factory reset switches it on again, so the setup hotspot stays recognizable.

| Color | Meaning |
|---|---|
| Steady red | hotspot / captive portal active (WiFi setup) |
| Red alternating with purple | hotspot active and sensors faulty |
| Blinking blue | WiFi connecting, or network lost |
| Green | PID control (full = relay ON, dimmed = relay OFF) |
| Cyan | hysteresis control (full = relay ON, dimmed = relay OFF) |
| Purple | no temperature data, neither from the remote source nor from the ENV III, relay OFF |
| Orange flash every 3 s | MQTT / Ecowitt selected but timed out: ENV III in use |
| Yellow flash every 3 s | MQTT broker configured but not reachable |
| Green / yellow alternating | PID auto-tune running |
| Dim white | thermostat off (standby) |
| Fast blue / white | firmware update in progress |
| Blinking white → steady | reset button held → factory reset |

## Status LED (Shelly)

The Shelly has a single LED (red on the Gen3): the states differ in rhythm. From top to bottom, the first one that applies wins.

| LED | Meaning |
|---|---|
| Steady on, while the device restarts | factory reset in progress |
| Very fast blinking (8 per second) | Shelly button held: after 5 s the factory reset starts |
| Fast blinking (4 per second) | firmware update in progress |
| Quick blinking (2 per second) | fault: no temperature data (remote source timed out) or internal overheating (NTC on the Gen3, chip temperature on the Gen4), with the output forced OFF; or, with the OpenTherm output, a fault reported by the boiler |
| Slow blinking (1 per second) | hotspot / captive portal active (WiFi setup) |
| One short flash every 2 s | WiFi connecting, or network lost (control continues) |
| Off | thermostat off, no heating request, or waiting for the first data after start |
| Steady on | heating / cooling request: relay closed or, with OpenTherm, boiler enabled |
| 3 pulses every 3 s | PID auto-tune running |
| 2 pulses every 3 s | MQTT broker configured but not reachable |

The pulses of the last two rows are short flashes when the LED is off and short interruptions when it is on, so they show in both cases. The *Status LED* switch (Settings → System, Home Assistant or `set/status_led`) switches the LED off completely; a factory reset switches it on again, so the setup hotspot stays recognizable.

## Factory defaults

Thermostat OFF, Heating, *Custom* profile with relay + MQTT output (*Heat pump* and *Boiler* profiles as in the [profiles](#control-profiles) table), hysteresis 0.5 °C, setpoint 20.0 °C (maximum 35 °C), manual setpoint (initial program as above, NTP `pool.ntp.org`, Italian time zone), ENV III source (Shelly: MQTT JSON), Ecowitt: gateway sensor and relative pressure, Ecowitt HTTP receiver on at port 8080, SW input disabled (Shelly), remote source timeout 120 s, offsets 0, altitude 0 m and pressure not reduced to sea level, Kp 0.5 / Ki 0.0005 / Kd 0, PID cycle 10 min, minimum ON/OFF 60 s, Tyreus-Luyben auto-tune with a 0.2 °C band, 3 measured cycles and maximum waits of 4 h rising and falling, MQTT disabled (port 1883, security None, automatic prefix, publish every 30 s), built-in MQTT server off (port 1883, anonymous access), relay not inverted, OpenTherm: flow from 30 to 60 °C, status LED on (Shelly too).

## Settings backup

There are many parameters, so the web UI can save them all to a file and load them back: *Settings → Settings backup*.

- **Download backup** saves a JSON file (`<device name>-settings-YYYYMMDD-HHMM.json`) on the computer or phone that shows the web UI. It contains every setting of the *Settings* page, the **weekly schedule** (all 7 days), the three **control profiles** with the one that is active, the switch *Thermostat* on or off, and, for information, name, MAC address, IP address and firmware version of the thermostat.
- **Not in the file**: the WiFi network and its password, *MQTT password* and *MQTT server password* (enter them again by hand after restoring on a new thermostat). The file is plain text and contains the broker address and the MQTT user name: keep it like any configuration file.
- **Restore** reads the file, shows what it contains and asks for confirmation, then writes the values one at a time with a progress bar: first the ordinary settings, then the profile that was active and its parameters, then the other two profiles, last the switch *Thermostat*. Values that are already equal are not written again. At the end the thermostat restarts and the page reloads by itself. If some value cannot be written (after one retry), the page lists it and the thermostat does not restart: press *Restore* again.
- **On another thermostat** (a different MAC address in the file) the *MQTT client ID*, the *MQTT topic prefix* and the switch of the [built-in MQTT server](#built-in-mqtt-server-multi-zone) of this one are kept, so two thermostats never end up with the same identity on the broker. If the file comes from the thermostat that runs the built-in server (broker left empty), the broker of this one becomes the IP address of that thermostat. Then check the *Ecowitt sensor* (each zone usually reads its own channel) and the broker.
- **Between models**: a file of the ESP32-S3 or M5 can be loaded on the Shelly and the other way round; the settings that this model does not have are left out, and a setting whose options differ is skipped and listed at the end.
- **Between languages**: the file uses its own keys, not the entity names, and the menus by position; a backup of the English version can be restored on the Italian version and vice versa.

## Verification

**On real hardware**, by the owner of the project (ESPHome 2026.11):
- the four versions built, installed and in use: ESP32-S3, M5Stack AtomS3 Lite, Shelly 1 Gen3 and Shelly 1 Gen4 (SW input, button, relay and LED checked, header pinout measured with probe firmwares); the Shelly 1 Gen4 with an Ecowitt gateway and an MQTT broker, December 2026;
- an Ecowitt gateway as temperature source, also through the built-in MQTT server running on a Shelly, with the gateway, an M5 and a second Shelly connected to it;
- the interface and the weekly schedule shown to a heating installer;
- the OpenTherm output of an M5 thermostat against the [boiler simulator](#opentherm-boiler-simulator-bench-test) on a second AtomS3 Lite, connected GPIO to GPIO with 1 kΩ resistors: 1511 requests and 1511 answers in 12 minutes, no receive errors; the thermostat showed status, flow setpoint, flow and return temperature, modulation and flame. The commands of the simulator gave on the thermostat: *Boiler fault* → status *Boiler fault*; *Hot water tap open* → *flame on · hot water*, modulation 100 %; *No response* → *No response from the boiler*, with flow, return, modulation, flame and fault empty until the simulator answers again; *Optional readings missing* → return and modulation empty. After about 5600 requests in 35 minutes, still no receive errors;
- the [settings backup](#settings-backup): a backup of an M5 restored on the same M5 after a factory reset (passwords entered again by hand), and on a Shelly 1 Gen3, where the settings the Shelly does not have were left out.

**Not yet tested on hardware**: the OpenTherm output with a real boiler, and therefore an OpenTherm adapter on a real line; the [adapter board](hardware/opentherm-adapter-shelly1/) of this project (version 1.0: works on the bench, not yet tested on a boiler; version 2.0 with the Grove connector: boards in production).

**On the PC**, at every change (`sh tests/run_tests.sh`, `sh tests/run_ui_tests.sh`, GitHub Actions):
- the control logic with a thermal simulation (hysteresis, auto-tune and PID in heating and cooling, fail-safe, MQTT/Ecowitt → ENV III fallback, thermal protection, LED colors and blink patterns of the Shelly LED);
- the OpenTherm output with a boiler model: after settling the temperature stays at 20.00 ± 0.01 °C with the boiler always on and the flow modulating between 43.8 and 44.2 °C (no start or stop in 6 hours); flow 0 with a warm room, sensor fault and *Cooling* mode; auto-tune at the maximum flow; states of the OpenTherm line;
- the boiler simulator against a model of how ESPHome's `opentherm` component writes and reads the line (500 µs half-bits; reception sampled every 200 µs with the same decision rules): 3000 messages in each direction with random timer phases, interrupt delays up to 150 µs and transmit jitter up to 60 µs; then the simulated boiler through the protocol (flow settling, cycling below the minimum output, fault, missing readings, hot water, unknown IDs, loss of the link);
- all the lambdas of the five YAML files and the C++ headers, compiled with g++ against reconstructed ESPHome/ESP-IDF interfaces (the environment where the code was written has no ESPHome);
- the MQTT bridge with a simulated esp-mqtt client (sanitizers on), including the parsing of the Ecowitt GW3000 payload and the retained flag;
- the Ecowitt HTTP receiver with a simulated ESP-IDF server (fragmented POST, payload in the path, bad requests, port change);
- the built-in MQTT server on real sockets with an MQTT client written for the purpose (73 checks, also under AddressSanitizer): 3.1 / 3.1.1 / 5 clients, wildcards, retained, last will, keepalive, QoS 1 and 2, authentication, client limit, takeover by client ID, persistent sessions, fragmented and large packets, slow clients, forwarding of Ecowitt HTTP data, port change;
- the weekly schedule (reading/writing the days, override, slot changes, pause during auto-tune, setpoint maximum limit) and the conversion of `dateutc`;
- the control profiles: factory values, storage as text, switching from one profile to another and back, adoption of the existing settings after the update, out-of-range values, auto-tune stopped on a profile change;
- the web UI in headless Chrome against a server that imitates the ESPHome web_server v3 API (desktop and mobile, URLs by object_id and by name, ESP32-S3/M5 and Shelly entity sets, Schedule page, OpenTherm card, settings backup and restore on the same thermostat and on another one).

GitHub Actions also builds every firmware, and the probe firmware of the Gen4, with ESPHome 2026.11.2.

## Troubleshooting

- **`the ESP-IDF 'mqtt' component is not part of this build`**: the ESPHome version excludes the MQTT component of ESP-IDF and `__init__.py` could not enable it again. Add the managed component `espressif/mqtt` under `esp32: framework:` (with the `components:` syntax of your ESPHome version) and report the version used.
- **ENV III not found**: check wiring and pins (on the Shelly: adapter v2.0 fully inserted, Grove cable plugged in); the `i2c` scan at start-up must show 0x44 (SHT30) and 0x70 (QMP6988).
- **Ecowitt: no data**: check with MQTT Explorer the exact topic and that the payload contains the chosen channel (e.g. `temp1f` for CH1). The log shows `Ecowitt data on '…' has no value for sensor '…'` if the channel is missing.
- **Shelly: unrealistic "Device temperature"**: on the Gen3 the NTC is not calibrated; compare it, cold, with the room temperature. If the reading were far off, adjust the protection thresholds. On the Gen4 it is the chip temperature, normally about 20 °C above the room.
- **OpenTherm "No response from the boiler"**: check the 3.3 V supply of the adapter, the crossed connections (OUT → input, IN → output) and the two wires to the OpenTherm terminals of the boiler; check in the manual that the boiler really has OpenTherm. With the pins swapped, or a different adapter, the component receives no valid answer: the log shows `opentherm` errors. The [boiler simulator](#opentherm-boiler-simulator-bench-test) separates a wiring problem of the thermostat from a problem of adapter or boiler.
- **MQTT server "Error: cannot listen on port …"**: the port is already used (80 by the web UI, 8080 by the Ecowitt receiver): choose another one. The server retries by itself every 30 s.
- **The thermostat with the server does not connect to itself**: *MQTT enabled* must be on and the broker address empty (or `127.0.0.1`); with user and password set in the server and a different user in *MQTT broker*, the one of *MQTT broker* is used.
- **MQTT "Error: broker refused connection"**: credentials or permissions on the broker. **"TLS certificate verification failed"**: try *TLS (CA bundle)* or switch off *Verify hostname* if you use an IP address.

## Contributing

- **OpenTherm**: if you have an OpenTherm boiler, please open a report with the [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose) form: brand and model, adapter, status shown, available readings and a few lines of log. Knowing that it works is useful too. The same form is the place for reports on the [adapter board](hardware/opentherm-adapter-shelly1/).
- **Problems**: *Problem report* form, with board, firmware and ESPHome versions, log.
- **Code changes**: before the pull request, `sh tests/run_tests.sh` and `sh tests/run_ui_tests.sh`; GitHub Actions runs them again and builds every firmware. The interface texts are in English; the Italian version is generated with `python3 tools/make_ita.py`, which lists the new texts to translate in `tools/i18n_it.py`.

## License and credits

Code, documentation and the adapter board in `hardware/` are released under the [MIT](LICENSE) license.

The project uses [ESPHome](https://esphome.io) and its `opentherm` component; the reference adapter is the *OpenTherm Adapter* by [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), whose circuit is also used by the adapter board of this project. OpenTherm is a trademark of the OpenTherm Association; Ecowitt, Shelly and M5Stack are trademarks of their respective owners. The project is not affiliated with any of them.
