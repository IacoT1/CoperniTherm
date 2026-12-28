# Features

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/features.md)

Every feature in detail.

- **Modern web UI** built into the firmware (nothing loaded from the internet): *Home* page with the name of the room, temperature, humidity, atmospheric pressure, dial and setpoint in 0.1 °C steps; *Schedule* page with the weekly program; *Settings* page divided into sections (thermostat, outputs, valves, sensor, clock, MQTT, zones, network, system), each with its state in the menu, explanations on request and rarely used values closed; live log, factory reset and **firmware update**, which checks that the file is for this board.
- **Web login** (optional): an installer password for the whole web UI, its commands and the firmware upload, and a user password for *Home* and *Schedule* only, set from the web UI; see [Web login](install.md#web-login).
- **Open hotspot + captive portal** for the WiFi setup; the hotspot switches itself off as soon as the connection succeeds.
- **Thermostats of the network**: *Settings → Network* lists every CoperniTherm of the network with the name of its room and its address (mDNS), without looking in the router.
- **Factory reset** from the web UI (with confirmation) or by holding the **physical button** for 5 s: erases everything (WiFi included) and restarts in hotspot mode.
- **Temperature source**, three choices:
  - **ENV III (SHT30 + QMP6988)** on I²C (on the Shelly only through the [OpenTherm adapter v2.0](hardware.md#env-iii-on-the-shelly-adapter-v20));
  - **MQTT (JSON)**: a topic with `{"temperature": .., "humidity": .., "pressure": ..}` (humidity and pressure optional);
  - **Ecowitt**: the data of an Ecowitt gateway, sent **directly to the thermostat over HTTP** (no broker needed) or through MQTT, with a choice of the temperature sensor (gateway, external CH1…CH8, outdoor array, WN34 temperature probes CH1…CH8) and of the pressure (relative or absolute), see [Ecowitt](sensors.md#ecowitt).

  With a remote source, if no data arrives within the timeout (default 120 s) the thermostat switches **automatically** to the ENV III and goes back to the remote source when the data resumes; without a local sensor (a Shelly without the ENV III) the relay goes OFF. Humidity and pressure follow the active source; if the remote message does not contain them, the ENV III values are used. Separate calibration offsets for the local and the remote sensor (MQTT and Ecowitt share the same).
- **Sea-level pressure** (optional): with the *Altitude* set, the absolute pressure of the QMP6988 and/or the one received over MQTT can be reduced to sea level, with two separate switches (*Settings → Sensor → Atmospheric pressure*).
- **Weekly schedule**: one setpoint for every hour of the 7 days, with *Manual* / *Schedule* mode; time from NTP (server chosen in the web UI) or, without it, from the Ecowitt gateway; see [Weekly schedule](control.md#weekly-schedule).
- **Control**: hysteresis (0.1 °C steps) or **PID** with time-proportioned relay and **auto-tune** (relay method, Ziegler-Nichols / Tyreus-Luyben / No overshoot rules).
- **OpenTherm** for modulating boilers: with an OpenTherm adapter the PID computes the **flow temperature** and sends it to the boiler, instead of switching it on and off; the web UI shows flow, return, modulation, flame and faults read from the boiler. The compatibility options have the names and meanings of the OTGateway project, so that the settings its users found for many boilers can be copied ([Boiler compatibility](boilers.md#boiler-compatibility)). ON/OFF systems keep using the relay. See [OpenTherm](opentherm.md#opentherm-modulating-boilers).
- **Control profiles** *Heat pump*, *Boiler* and *Custom*: each one has its own control parameters and its own **outputs**: relay, OpenTherm and radiator valves, alone or together, with the request always on MQTT; see [Outputs](control.md#outputs).
- **Heating or cooling**, selectable.
- **Fail-safe**: with any fault of the temperature sensors the relay is forced OFF (the pressure is only informative). On the Shelly, also on internal overheating (NTC on the Gen3, chip temperature on the Gen4).
- **MQTT on custom topics**, with broker, port, credentials, TLS and prefix configurable **at runtime** from the web UI.
- **Radiator valves**: up to 6 Shelly BLU TRV per thermostat over Bluetooth, without a gateway, open as much as the PID asks; the page shows position, battery and the temperature next to the radiator compared with the room; see [Radiator valves](valves.md).
- **Zone control**: one thermostat per room, each with its valve and its schedule; the thermostat wired to the boiler switches it on only while at least one room asks for heat, after its valve has opened, and with OpenTherm sets the flow temperature for the most demanding room; see [Zone control](zones.md).
- **Built-in MQTT server** for houses without a broker: switched on on **one** thermostat, it accepts the Ecowitt gateway and the other thermostats (up to 32 clients), so a multi-zone system works without a Raspberry Pi; see [Built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone).
- **Inverted relay** (*Relay inverted*): the contact opens instead of closing on demand, for normally open zone valves; see [Inverted relay](control.md#inverted-relay).
- **Settings backup** to a JSON file and restore from the web UI, weekly schedule and the three control profiles included; also to copy the configuration to a new thermostat. See [Settings backup](install.md#settings-backup).
- **Home Assistant** through the native ESPHome API, independent of the custom MQTT topics.
- **OpenTherm boiler simulator** for the bench: a second ESP32 answers the thermostat like a modulating boiler, with faults and missing readings on command; see [OpenTherm boiler simulator](opentherm.md#opentherm-boiler-simulator-bench-test).
