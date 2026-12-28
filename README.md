# CoperniTherm – the smart thermostat for ESPHome

[![tests](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml/badge.svg)](https://github.com/IacoT1/CoperniTherm/actions/workflows/tests.yml)

**English** · [Italiano](README.it.md)

**A Shelly or a small ESP32 board becomes a complete thermostat, with its own web page.** It works by itself, with no cloud, no app and no account, and together with Home Assistant, Node-RED and Ecowitt.

**[▶ Install it from the browser](https://iacot1.github.io/CoperniTherm/)** · [Download](https://github.com/IacoT1/CoperniTherm/releases/latest) · [Documentation](#documentation)

![CoperniTherm on a computer and on a phone](docs/img/hero.png)

## What it does

<table>
<tr>
<td width="50%"><img src="docs/img/schedule.png" alt="Weekly schedule"></td>
<td><b>A temperature for every hour of the week.</b><br>Tick the hours, type the temperature, copy the day to the others.</td>
</tr>
<tr>
<td><b>It learns your house.</b><br>Simple on/off control, or a PID that finds its own values with the auto-tune. Three profiles: heat pump, boiler, custom. Heating and cooling.</td>
<td><img src="docs/img/pid.png" alt="PID and auto-tune"></td>
</tr>
<tr>
<td><img src="docs/img/zones.png" alt="Zones"></td>
<td><b>One thermostat per room, one boiler.</b><br>Every room has its temperature and its schedule. The boiler runs only while a room asks for heat. <a href="docs/en/zones.md">Zones</a></td>
</tr>
<tr>
<td><b>It drives the flame, not just the switch.</b><br>With OpenTherm a modulating boiler heats the water only as much as needed. A boiler simulator is included, to see it at work on the desk. <a href="docs/en/opentherm.md">OpenTherm</a></td>
<td><img src="docs/img/opentherm.png" alt="OpenTherm boiler"></td>
</tr>
<tr>
<td><img src="docs/img/mqtt_server.png" alt="Built-in MQTT server"></td>
<td><b>No Raspberry needed.</b><br>The MQTT server is inside the thermostat: the other rooms and the Ecowitt gateway connect to it. <a href="docs/en/mqtt.md">MQTT</a></td>
</tr>
<tr>
<td><b>A valve on every radiator.</b><br>Up to 6 Shelly BLU TRV over Bluetooth, with no gateway: they open as much as the room needs. <a href="docs/en/valves.md">Radiator valves</a></td>
<td><img src="docs/img/valves.png" alt="Radiator valves"></td>
</tr>
<tr>
<td><img src="hardware/sensor-base-wn31/docs/render.png" alt="The Ecowitt sensor on its table base"></td>
<td><b>It heats the room you are in.</b><br>The temperature comes from a wireless Ecowitt sensor, not from a box on the wall. Watch a film in the living room, then take the sensor to the bedroom: CoperniTherm follows you. <a href="hardware/sensor-base-wn31/">Table base</a></td>
</tr>
</table>

Also: relay for normally open or closed valves, backup of the settings, updates and log from the web page, login. If the sensor stops answering, the heating switches off. [All the features](docs/en/features.md)

![The same pages on a phone](docs/img/phones.png)

## Choose the board

| Board | Relay | Room temperature from |
|---|---|---|
| **Shelly 1 Gen3**, **Shelly 1 Gen4** | on board | Ecowitt, MQTT, or ENV III with the [adapter board](hardware/opentherm-adapter-shelly1/) |
| **M5Stack AtomS3 Lite** | external module | ENV III on its connector, Ecowitt, MQTT |
| **ESP32-S3-Zero** (Waveshare) | external module | ENV III, Ecowitt, MQTT |

*ENV III* is the M5Stack sensor of temperature, humidity and pressure. *Ecowitt* is any gateway with its wireless sensors, one for each room.

<p>
<img src="docs/img/m5_env3.jpg" height="230" alt="M5Stack AtomS3 Lite with the ENV III sensor">
<img src="hardware/opentherm-adapter-shelly1/v2.0/docs/photo_shelly1g3_g4.jpg" height="230" alt="Shelly 1 Gen3 and Gen4 with the adapter board">
<img src="hardware/opentherm-adapter-shelly1/v2.0/docs/photo_shelly1g4_env3.jpg" height="230" alt="Shelly 1 Gen4 with the adapter board and the ENV III sensor">
</p>

*The AtomS3 Lite with its sensor, and the [adapter board](hardware/opentherm-adapter-shelly1/) for the Shelly: OpenTherm and a connector for the ENV III. KiCad files and everything needed to order it assembled.*

## Start in five minutes

![From the cable to the room temperature: real times with an AtomS3 Lite](docs/img/install.jpg)

1. **Install**: open the [installation page](https://iacot1.github.io/CoperniTherm/), connect the board, press the button. For the Shelly see [its header](docs/en/hardware.md#shelly-1-gen3-version).
2. **WiFi**: choose your network from the browser, or from the hotspot that the thermostat opens.
3. **Open its page**: in *Settings* choose the sensor and the outputs.

That is enough to look around, even before connecting a relay or a sensor. Prefer to build it yourself? [Installation and setup](docs/en/install.md)

## Documentation

- **Use it**: [Installation](docs/en/install.md) · [Features](docs/en/features.md) · [Control and schedule](docs/en/control.md) · [Temperature sources](docs/en/sensors.md) · [Zones](docs/en/zones.md) · [Radiator valves](docs/en/valves.md) · [MQTT](docs/en/mqtt.md) · [Troubleshooting](docs/en/troubleshooting.md)
- **OpenTherm**: [Connect your boiler](docs/en/try-your-boiler.md) · [How it works](docs/en/opentherm.md) · [Boilers and their options](docs/en/boilers.md)
- **Make it**: [Boards and wiring](docs/en/hardware.md) · [Adapter board for the Shelly](hardware/opentherm-adapter-shelly1/) · [Development and tests](docs/en/development.md)

Questions, photos of your installation, ideas: [issues](https://github.com/IacoT1/CoperniTherm/issues) and the [thread on the Home Assistant forum](https://community.home-assistant.io/t/1037234).

## The name

The owner of the project calls artificial intelligence a *Copernican revolution*, and wanted to show that it can build machines that work, for useful and peaceful purposes. There is a fire in the story too: among his predecessors Copernicus named Philolaus, who had moved the Earth away from the centre of the cosmos and put there a fire, which he called the hearth. A thermostat looks after the fire at the centre of a house.

Developed with AI (Claude).

## License and credits

Copyright (C) 2026 IacoT1. Code and documentation: [GNU GPL v3 or later](LICENSE). Adapter board and table base: [CERN-OHL-S v2](hardware/opentherm-adapter-shelly1/LICENSE).

Built on [ESPHome](https://esphome.io). The circuit of the adapter is that of the *OpenTherm Adapter* by [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter). Names and meanings of the boiler options, and the [list of boilers](https://github.com/Laxilef/OTGateway/wiki/Boilers), come from the years of work of the developers and users of **[OTGateway](https://github.com/Laxilef/OTGateway)**: thank you. Its code (GPL-3.0) is not used here.

OpenTherm is a trademark of the OpenTherm Association; Ecowitt, Shelly and M5Stack are trademarks of their respective owners. The project is not affiliated with any of them. Pictures of the interface with simulated values.
