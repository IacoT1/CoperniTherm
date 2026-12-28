# Development and tests

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/development.md)

Project structure, how CoperniTherm is tested, and how to contribute.

## Project structure

```
├── smart-thermostat.yaml        ESP32-S3 project
├── thermostat-m5.yaml           M5Stack AtomS3 Lite project
├── thermostat-shelly1g3.yaml    Shelly 1 Gen3 project (MQTT / Ecowitt only)
├── thermostat-shelly1g4.yaml    Shelly 1 Gen4 project (MQTT / Ecowitt only)
├── valves.yaml                  radiator valves over Bluetooth, included by the four thermostats (one line)
├── opentherm-boiler-sim.yaml    OpenTherm boiler simulator (bench tool, M5Stack AtomS3 Lite)
├── secrets.yaml.example         template of secrets.yaml (API keys, one per project)
├── components/tstat/            local component of the thermostats (loaded by external_components)
│   ├── __init__.py              adds Espressif's MQTT client and the TLS options to the build
│   ├── tstat_core.h             control logic (sources, hysteresis, PID, auto-tune, OpenTherm, LED)
│   ├── tstat_mqtt.h             MQTT bridge configurable at runtime (esp-mqtt)
│   ├── tstat_http.h             HTTP receiver of the Ecowitt data (ESP-IDF server on its own port)
│   ├── tstat_broker.h           built-in MQTT server (MQTT 3.1 / 3.1.1 / 5 broker on lwIP sockets)
│   ├── tstat_zones.h            zone control: messages of the rooms, request to the boiler
│   ├── tstat_login.h            login of the web UI: installer and user passwords, sessions
│   ├── tstat_webgate.h          checks every request of the web UI against the login
│   ├── tstat_net.h              thermostats of the network: mDNS service and list for Settings -> Network
│   ├── tstat_secrets.h          passwords: written by the entities, never readable from them
│   ├── tstat_model.h            model, language and version, read by the web UI in an update file
│   ├── tstat_clock.h            clock: SNTP with configurable server, time zone, time from the Ecowitt gateway
│   └── tstat_mqtt_ca.h          custom CA for "TLS (custom CA)"
├── components/blutrv/           Shelly BLU TRV valves: trv_core.h (pairing, positions, checks; no ESPHome),
│                                blutrv.h (Bluetooth of the ESP32, flash, page, MQTT)
├── components/otsim/            boiler simulator: boiler side of the OpenTherm protocol and thermal model
├── www/app.js, www/app.css      shared web UI (embedded in the firmware as /0.js and /0.css)
├── hardware/opentherm-adapter-shelly1/  OpenTherm adapter board for the Shelly 1 Gen3 / Gen4, v1.0 and v2.0 with Grove (KiCad, Gerbers, JLCPCB files)
├── docs/                        documentation pages (en, it) and images
├── tests/                       simulations and tests used for the verification (not needed to build)
├── site/                        installation page (GitHub Pages), completed by tools/install_page.py
├── tools/public_build.py        builds the ready-made files of a release, without secrets
├── tools/make_ita.py            builds the Italian version (texts in tools/i18n_it.py)
├── tools/set_github.py          puts the GitHub account and repository name in the links
├── tools/shelly1g4-probe.yaml   probe firmware used to map the pins of the Shelly 1 Gen4
├── .github/                     GitHub Actions (tests, binaries, installation page) and issue forms
└── LICENSE                      GNU GPL v3 or later (adapter board: CERN-OHL-S v2, in its folder)
```

The four thermostat YAML files differ only in the hardware (the Shellys also have the SW input, a single LED instead of the RGB one, the ENV III only through the OpenTherm adapter v2.0, and a thermal protection on the NTC of the Gen3 or on the chip temperature of the Gen4): a change to `components/` or `www/` applies to all of them (rebuild the firmwares). The web UI shows only the fields of the entities present on the device. The **Italian version** is generated from this one with `python3 tools/make_ita.py` (it creates `../thermostat-esphome-ita`): the script translates the interface, the entity names, the options and the status texts, and reports every English text it no longer finds, so the two versions stay aligned.

## Verification

**On real hardware** (ESPHome 2026.11 and 2026.12):
- the four versions built, installed and in use: ESP32-S3, M5Stack AtomS3 Lite, Shelly 1 Gen3 and Shelly 1 Gen4 (SW input, button, relay and LED checked, header pinout measured with probe firmwares); the Shelly 1 Gen4 with an Ecowitt gateway and an MQTT broker, December 2026;
- [zone control](zones.md) and web login on the bench: an M5 for the boiler, a Shelly 1 Gen3 and a Gen4 for the rooms; requests of one and two rooms, valve opening time, a room without power, MQTT server off;
- an Ecowitt gateway as temperature source, also through the built-in MQTT server running on a Shelly, with the gateway, an M5 and a second Shelly connected to it;
- the interface and the weekly schedule shown to a heating installer;
- the OpenTherm output of an M5 thermostat against the [boiler simulator](opentherm.md#opentherm-boiler-simulator-bench-test) on a second AtomS3 Lite, connected GPIO to GPIO with 1 kΩ resistors: 1511 requests and 1511 answers in 12 minutes, no receive errors; the thermostat showed status, flow setpoint, flow and return temperature, modulation and flame. The commands of the simulator gave on the thermostat: *Boiler fault* → status *Boiler fault*; *Hot water tap open* → *flame on · hot water*, modulation 100 %; *No response* → *No response from the boiler*, with flow, return, modulation, flame and fault empty until the simulator answers again; *Optional readings missing* → return and modulation empty. After about 5600 requests in 35 minutes, still no receive errors;
- the Shelly BLU TRV radiator valve (V2, firmware 1.5.1) on an R.B.M. M30 × 1.5 valve on the bench, driven over Bluetooth by an M5 with a test firmware that has the same protocol and the same way of sending and checking a position: 195 positions in 32 hours (20 % ↔ 80 % every 10 minutes), none lost and one sent again; 3 connections out of about 400 refused by the radio (status 133) and taken up at the next attempt; the same travel of the motor every time (1276 steps for 60 %); battery still at 100 %; paired again after *Forget* with the valve already on its radiator; calibration; a position set by hand on the valve read back;
- the [settings backup](install.md#settings-backup): a backup of an M5 restored on the same M5 after a factory reset (passwords entered again by hand), and on a Shelly 1 Gen3, where the settings the Shelly does not have were left out.

OpenTherm, the [adapter board](../../hardware/opentherm-adapter-shelly1/) (v1.0 and v2.0) and [zone control](zones.md) are verified on the bench, with the simulator in the place of the boiler and the thermostats in the place of the rooms. The [radiator valves](valves.md) in CoperniTherm (several valves, PID cycle, *Valves* section) are verified on the PC, with the four firmwares built.

**On the PC**, at every change (`sh tests/run_tests.sh`, `sh tests/run_ui_tests.sh`, GitHub Actions):
- the control logic with a thermal simulation (hysteresis, auto-tune and PID in heating and cooling, fail-safe, MQTT/Ecowitt → ENV III fallback, thermal protection, LED colors and blink patterns of the Shelly LED);
- the opening of the radiator valves: the PID output of the own room, closed with the thermostat off and without a temperature, never the requests of the zones;
- the radiator valves against simulated valves (`tests/trv_test.cpp`, about 250,000 checks): one to six valves paired, the seventh refused, every mix of what a valve accepts and of how it announces its pairing mode, a PIN asked, given or wrong; positions with the 3 % threshold and the PID cycle, closed and fully open at once, the newest value instead of a queue; a valve moved by hand, or with its own thermostat switched on from an app, put back within 30 minutes; return to its own thermostat; *Forget*, also out of reach; calibration while the valve refuses or drops the link; a valve out of reach that does not hold up the others; restart with the valves known; radio off. Then 150 runs of three valves with random faults (lost links, status 133, valves that do not move or do not answer, refused encryption): every job ends, and the position known for a valve is always the one it has;
- the OpenTherm output with a boiler model: after settling the temperature stays at 20.00 ± 0.01 °C with the boiler always on and the flow modulating between 43.8 and 44.2 °C (no start or stop in 6 hours); flow 0 with a warm room, sensor fault and *Cooling* mode, where the relay and MQTT follow the request for cold; the relay threshold (6 switches in 3 simulated days, with a sensor in 0.1 °C steps); auto-tune at the maximum flow; states of the OpenTherm line;
- the boiler simulator against a model of how ESPHome's `opentherm` component writes and reads the line (500 µs half-bits; reception sampled every 200 µs with the same decision rules): 3000 messages in each direction with random timer phases, interrupt delays up to 150 µs and transmit jitter up to 60 µs; then the simulated boiler through the protocol (flow settling, cycling below the minimum output, fault, missing readings, hot water, unknown IDs, loss of the link);
- all the lambdas of the five YAML files and the C++ headers, compiled with g++ against reconstructed ESPHome/ESP-IDF interfaces (the environment where the code was written has no ESPHome);
- the passwords, on an emulated ESP32-C3 (QEMU) with the Python library of ESPHome as client: never readable from the API, still valid after the update from v1.15.0 and after a restart;
- the MQTT bridge with a simulated esp-mqtt client (sanitizers on), including the parsing of the Ecowitt GW3000 payload and the deletion of the old retained messages, also checked with Mosquitto: the 18 topics of a v1.14.0 deleted, those of other devices untouched;
- the Ecowitt HTTP receiver with a simulated ESP-IDF server (fragmented POST, payload in the path, bad requests, port change);
- the built-in MQTT server on real sockets with an MQTT client written for the purpose (96 checks, also under AddressSanitizer): 3.1 / 3.1.1 / 5 clients, wildcards, retain flag ignored, last will, keepalive, QoS 1 and 2, authentication, client limit, little free memory, takeover by client ID, persistent sessions, fragmented and large packets, slow clients, clients that try to fill the memory, forwarding of Ecowitt HTTP data, port change;
- the same server on an emulated ESP32-C3 (QEMU, not part of the repository tests), with thermostats that publish and the delays of a WiFi network: 32 clients take 32 KB of RAM, plus up to 42 KB for an instant when a message goes to all of them; with only 55 KB free it stops at 10 clients, without restarts. Then, with 110 KB free, nine ways of filling its memory for 20 s each (floods of messages, acknowledgements never read, packets never completed, endless subscriptions, up to 29 clients that do not read): no restart, the two thermostats always connected, at least 15 KB free;
- zone control with a simulated clock: boiler without a sensor, valve opening time, change from one zone to another, minimum times, silent zones, restart, own sensor fault, heating and cooling, OpenTherm flow temperature, list full; and the web login (two passwords and their roles, sessions, wrong passwords, change of the user password, switch-off);
- the list of the thermostats of the network (`tests/net_test.cpp`): this thermostat first, the same host answering twice merged, order by room, at most 24 others, JSON text;
- the weekly schedule (reading/writing the days, override, slot changes, pause during auto-tune, setpoint maximum limit) and the conversion of `dateutc`;
- the control profiles: factory values, storage as text, switching from one profile to another and back, adoption of the existing settings after the update, out-of-range values, auto-tune stopped on a profile change;
- the web UI in headless Chrome against a server that imitates the ESPHome web_server v3 API (desktop and mobile, URLs by object_id and by name, ESP32-S3/M5 and Shelly entity sets, Schedule page, the sections of Settings on computer and phone, OpenTherm card, zones, radiator valves with and without them in the firmware, settings backup and restore on the same thermostat and on another one, web login with installer and user passwords, sessions and refused commands, *Network* section with its search started only while it is open).

GitHub Actions also builds every firmware, and the probe firmware of the Gen4, with ESPHome 2026.11.2 (ESP-IDF 5) and 2026.12.2 (ESP-IDF 6).

## Releases

Publishing a release starts two workflows: `binaries` builds the four ready-made firmwares with `tools/public_build.py`, checks that each file is what its name says and attaches them to the release; `install page` then publishes the [installation page](https://iacot1.github.io/CoperniTherm/) with the same files. If the tag and the version in the YAML files differ, nothing is attached.

## How it is tested

- every statement of the documentation is meant to be checkable: the [Verification](#verification) section separates what was tested on real hardware from what was tested only in simulation;
- the tests in `tests/` are the working method: a thermal simulation of the control loop, the web interface in a browser against a server that imitates ESPHome, the MQTT server on real sockets, the OpenTherm line. GitHub Actions runs them on every change, together with an ESPHome build of every firmware;
- real hardware found what simulation could not: the pinout of the Shelly 1 Gen3 and Gen4 headers was measured with probe firmwares written for the purpose, and the filter of the SW input was corrected after a test on the device;
- the discussion with a heating installer produced the built-in MQTT server (many houses have no broker), the inverted relay (normally open zone valves) and the OpenTherm output.

## Contributing

- **OpenTherm**: if you have an OpenTherm boiler, please open a report with the [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose) form: brand and model, adapter, status shown, available readings, the *Link* line of *Settings → Outputs → OpenTherm boiler* (requests, missed answers, longest gap), the compatibility options you changed and a few lines of log. Knowing that it works with the default settings is useful too. The same form is the place for reports on the [adapter board](../../hardware/opentherm-adapter-shelly1/).
- **Problems**: *Problem report* form, with board, firmware and ESPHome versions, log.
- **Code changes**: before the pull request, `sh tests/run_tests.sh` and `sh tests/run_ui_tests.sh`; GitHub Actions runs them again and builds every firmware. The interface texts are in English; the Italian version is generated with `python3 tools/make_ita.py`, which lists the new texts to translate in `tools/i18n_it.py`.
