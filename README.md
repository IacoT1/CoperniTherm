# CoperniTherm – smart thermostat for ESPHome

[![tests](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml/badge.svg)](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml)

ESPHome firmware for a smart thermostat, in four versions that share the web interface and the control logic:

| Project | File | Board |
|---|---|---|
| **Smart Thermostat** | `smart-thermostat.yaml` | ESP32-S3FH4R2 (e.g. Waveshare ESP32-S3-Zero), 4 MB flash / 2 MB PSRAM, WS2812 LED |
| **Thermostat-M5** | `thermostat-m5.yaml` | M5Stack AtomS3 Lite C124 (ESP32-S3FN8), 8 MB flash, no PSRAM, WS2812 LED |
| **Thermostat-Shelly1G3** | `thermostat-shelly1g3.yaml` | Shelly 1 Gen3 (ESP-Shelly-C38F = ESP32-C3, 8 MB flash), dry-contact relay, SW input, internal NTC, red LED; ENV III with the [OpenTherm adapter](hardware/opentherm-adapter-shelly1/) v2.0 |
| **Thermostat-Shelly1G4** | `thermostat-shelly1g4.yaml` | Shelly 1 Gen4 (ESP-Shelly-C68F = ESP32-C6, 8 MB flash), dry-contact relay, SW input, LED; ENV III with the [OpenTherm adapter](hardware/opentherm-adapter-shelly1/) v2.0 |

The ESP32-S3 and M5 versions use the M5Stack **ENV III** (U001-C) as local sensor; on the Shellys it is optional, on the Grove connector of the [OpenTherm adapter board](hardware/opentherm-adapter-shelly1/) v2.0. All versions can also take the temperature from MQTT or from an **Ecowitt** gateway.

**English** · [Italiano](README.it.md)

![Home page](docs/img/home.png)

<p><img src="docs/img/phone.png" width="250" alt="Home page on a phone"> <img src="docs/img/opentherm.png" width="420" alt="OpenTherm boiler card"></p>

*Web interface screenshots taken from the test mock server, with simulated values.*

Developed with AI (Claude).

## Features

- **Web UI** built into the firmware: *Home*, *Schedule* and *Settings* pages, live log, firmware update, optional login.
- **Temperature** from the ENV III, from MQTT (JSON) or from an Ecowitt gateway, with automatic fallback to the local sensor.
- **Control**: hysteresis or **PID** with auto-tune, heating or cooling, three **control profiles** (heat pump, boiler, custom).
- **Outputs**: relay (also inverted, for normally open zone valves) and **OpenTherm** for modulating boilers, alone or together; the request is always on MQTT.
- **Weekly schedule**, one setpoint for every hour.
- **Zone control**: one thermostat per room, and the boiler runs only while at least one room asks for heat.
- **Built-in MQTT server** for houses without a broker (multi-zone).
- **Home Assistant** through the native ESPHome API; **settings backup** to a file.
- **Fail-safe**: relay OFF with any sensor fault, and on overheating on the Shelly.

All the details: [Features](docs/en/features.md).

## Quick start

1. Copy the folder into the ESPHome configuration directory and create `secrets.yaml` from `secrets.yaml.example` (never publish it).
2. Flash once over USB, for example `esphome run smart-thermostat.yaml` (the Shellys need some care: [Hardware](docs/en/hardware.md)). Later updates go over the air.
3. Connect to the open hotspot of the thermostat (for example `smart-thermostat-xxxxxx`) and choose your WiFi network in the page that opens.
4. Open the web UI (`http://smart-thermostat-xxxxxx.local` or the IP address): choose the temperature source and, in the control profile, the outputs.
5. Switch the thermostat on with the *Thermostat* button of the Home page.

Step by step: [Installation and setup](docs/en/install.md).

## Try it with your boiler

The OpenTherm output has been tested only against a boiler simulator so far. If you have an OpenTherm boiler, [Try it with your boiler](docs/en/try-your-boiler.md) explains what you need, what to check and how to send a report. Every report helps, also "it works".

## Documentation

| Page | Content |
|---|---|
| [Try it with your boiler](docs/en/try-your-boiler.md) | an OpenTherm test in a few steps, and the report |
| [Installation and setup](docs/en/install.md) | wiring, building, first flash, WiFi, web login, Home Assistant, backup, factory defaults |
| [Features](docs/en/features.md) | every feature in detail |
| [Hardware](docs/en/hardware.md) | Shelly 1 Gen3 and Gen4, ENV III on the Shelly, LEDs, power consumption, flash wear |
| [Temperature sources](docs/en/sensors.md) | atmospheric pressure, Ecowitt |
| [Control](docs/en/control.md) | weekly schedule, control logic, control profiles, inverted relay |
| [Zone control](docs/en/zones.md) | one thermostat per room and one boiler |
| [OpenTherm](docs/en/opentherm.md) | adapter, operation, readings, boiler simulator |
| [Boiler compatibility](docs/en/boilers.md) | compatibility options, boilers reported by OTGateway users |
| [MQTT](docs/en/mqtt.md) | topics and commands, built-in MQTT server |
| [Troubleshooting](docs/en/troubleshooting.md) | common problems |
| [Development and tests](docs/en/development.md) | project structure, verification, contributing |
| [OpenTherm adapter board](hardware/opentherm-adapter-shelly1/) | board for the Shelly: KiCad, Gerbers, JLCPCB files |

## Boiler compatibility

Compatibility options with the names of the OTGateway project, all off by default, and the boilers reported by its users: [Boiler compatibility](docs/en/boilers.md).

## OpenTherm boiler simulator (bench test)

A second ESP32 answers the thermostat like a modulating boiler, to test OpenTherm on the bench: [OpenTherm boiler simulator](docs/en/opentherm.md#opentherm-boiler-simulator-bench-test).

## The name

The owner of the project calls artificial intelligence a *Copernican revolution*, and wanted to show that it can be used to build machines that work, for useful and peaceful purposes. *CoperniTherm* joins that idea to the thermostat. There is also a fire in the story: in *De revolutionibus* Copernicus named among his predecessors Philolaus, a Pythagorean of southern Italy who, almost two thousand years earlier, had moved the Earth away from the centre of the cosmos and put a fire there, which he called the hearth. A thermostat looks after the fire at the centre of a house.

## License and credits

Code, documentation and the adapter board in `hardware/` are released under the [MIT](LICENSE) license.

The project uses [ESPHome](https://esphome.io) and its `opentherm` component; the reference adapter is the *OpenTherm Adapter* by [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), whose circuit is also used by the adapter board of this project.

Thanks to the developers and the users of **[OTGateway](https://github.com/Laxilef/OTGateway)**: their years of work with real boilers, and the [list of boilers](https://github.com/Laxilef/OTGateway/wiki/Boilers) with the settings each one needed, are the basis of the [boiler compatibility](docs/en/boilers.md) of CoperniTherm. Its options keep the names and meanings of OTGateway so that the users of both projects recognise them. The code is written from scratch: OTGateway is released under GPL-3.0, and to respect that license no part of its code is used in CoperniTherm.

OpenTherm is a trademark of the OpenTherm Association; Ecowitt, Shelly and M5Stack are trademarks of their respective owners. The project is not affiliated with any of them.
