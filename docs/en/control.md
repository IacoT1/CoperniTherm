# Control

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/control.md)

The weekly schedule, the control logic, the control profiles and the inverted relay.

## Weekly schedule

*Settings → Schedule and clock → Setpoint mode*:
- **Manual**: the setpoint is set by hand (dial, Home Assistant, MQTT);
- **Schedule**: the setpoint follows the program of the **Schedule** page. A change by hand lasts until the next change of value in the program (the Home page shows *Override … until …*), then the program resumes.

![Schedule page](../img/schedule.png)

**Schedule** page: the arrows at the top choose the day (it starts from today); tick the hours, type the temperature and press **OK**, which loads it into all the ticked hours. *All* / *None* tick or clear every hour; *Copy this day to* copies the day to Mon–Fri, Saturday and Sunday, every day, or a single day. The *Week overview* shows the week in colors; a click on a row opens that day. Each hour runs from hh:00 to hh:59; values are limited to the setpoint range (5–35 °C). Initial program: 17 °C at night, 20 °C from 06 (Saturday and Sunday from 07) to 23.

The schedule needs the time:
- **NTP server**: `pool.ntp.org` by default; better the home router if it is an NTP server (e.g. OPNsense);
- **Time zone**: POSIX string with the daylight saving rules; for Italy `CET-1CEST,M3.5.0,M10.5.0/3` (default, also editable in `substitutions: default_time_zone`);
- without NTP, the time comes from the `dateutc` field that the Ecowitt gateway sends with every upload (HTTP or MQTT).

Until the time is known the setpoint stays as set (*Clock not synchronized*). During the PID auto-tune the program is paused, because a setpoint change would stop the test; it resumes at the end. Entities for Home Assistant: *Setpoint mode*, *Schedule status*, *Schedule setpoint*, *Schedule Monday … Sunday* (text of 24 values, hours 00…23), *Time status*, *Device time*.

## Control logic

![PID and auto-tune](../img/pid.png)

- **Hysteresis** (total band H centred on the setpoint): heating relay ON at `setpoint − H/2`, OFF at `setpoint + H/2`; the opposite in cooling.
- **PID**: output 0–100 % applied as a fraction of the *PID cycle time* (default 10 min). Units as in the ESPHome PID climate: Kp [1/°C], Ki [1/(°C·s)], Kd [s/°C]. Derivative on the measurement with filter, anti-windup.
- **Auto-tune**: from the Settings page → *Start auto-tune*. The relay is switched around the current setpoint until the oscillation is stable, then Kp/Ki/Kd are saved and the algorithm switches to PID. In a typical room it takes a few hours; it stops if the setpoint, mode or profile change, if the thermostat is switched off, or on a sensor fault.
  Options (*Settings → Thermostat → PID → Auto-tune options*, entities *Autotune …* in Home Assistant):
  - *Measured cycles* (1–5, default 3): oscillation cycles averaged for the result; one more cycle runs first, to settle, and is discarded. More cycles give a more precise result but a longer test. If the oscillation stays irregular, the result is accepted anyway after 2 × cycles + 4 cycles.
  - *Max rise time* / *Max fall time* (1–24 h, default 4 h): maximum wait for the temperature to rise above setpoint + band (heating: relay ON) or fall below setpoint − band (relay OFF). If a limit is exceeded the test fails and the message says which one. There is no overall limit: the duration comes from the cycles and the real times of the system. Very slow systems (storage tanks, floor heating, well insulated houses) need longer limits; better to widen the band a little than to use a single cycle.
  - If the temperature never goes past setpoint ± band by more than one step of the sensor (typical with readings in 0.1 °C steps), the result ends with *Amplitude = noise band*: the measured amplitude is the band itself, Ku comes out too low and the gains are on the safe side. A sensor with finer steps (ENV III) gives a real measure.
- **Minimum on / off time** (default 60 s): protection from short cycles (boilers, compressors). It applies at the first start too; it does not hold the relay on a fault. With the PID a pulse shorter than the minimum ON time is skipped and a pause shorter than the minimum OFF time keeps the relay on, so the usable output goes from *minimum ON / cycle* to *1 − minimum OFF / cycle* (Settings → PID → *Usable output*). The cycle should be at least three times *minimum ON + minimum OFF*: with 5 + 5 min in a 10 min cycle the PID can only give 0, 50 or 100 %, and the page shows a warning.
- **Fail-safe**: without a valid temperature (neither from the remote source nor from the ENV III) the relay and the MQTT output are OFF, the LED is purple and the *Sensor fault* entity is on. The relay is also OFF during OTA, reset and, on the Shelly, during the thermal protection.

## Control profiles

The same thermostat can drive very different systems, for example a heat pump through MQTT and a boiler with the relay. *Settings → Thermostat → Control profile* (entity *Control profile*, MQTT key `profile`) chooses among three profiles; each one keeps:

- algorithm, hysteresis, minimum ON/OFF times;
- Kp, Ki, Kd and PID cycle;
- auto-tune options (rule, band, cycles, maximum waits);
- **outputs**: *Relay*, *OpenTherm* and *Relay threshold*, see [Outputs](#outputs).

The web UI fields and the Home Assistant entities always show the active profile. Choosing a profile loads its values; every change, auto-tune result included, is saved in the active profile. Changing profile resets the PID and stops a running auto-tune. Setpoint, weekly schedule, temperature source and everything else are shared by the three profiles. To prepare a profile without driving the system, choose it with the thermostat off.

Factory values:

| | Heat pump | Boiler | Custom |
|---|---|---|---|
| Relay | off (MQTT only) | on | on |
| Algorithm, hysteresis | hysteresis 0.3 °C | hysteresis 0.5 °C | hysteresis 0.5 °C |
| Minimum ON / OFF | 15 min / 15 min | 60 s / 60 s | 60 s / 60 s |
| PID cycle | 60 min | 10 min | 10 min |
| Auto-tune | 2 cycles, waits 8 h / 8 h | 3 cycles, waits 4 h / 4 h | 3 cycles, waits 4 h / 4 h |

Kp 0.5 / Ki 0.0005 / Kd 0 and the Tyreus-Luyben rule with a 0.2 °C band for all. **After an update from an earlier version** the active profile is *Custom*, with the settings already present: the thermostat works exactly as before, until another profile is chosen.

From Node-RED, `{"profile":"boiler"}` on `<base>/set` is enough. In a message with several keys, `profile` and `setpoint_max` are applied first: the other values of the same message therefore go into the given profile, for example `{"profile":"heat_pump","hysteresis":0.4}`.

With several rooms and one boiler, the outputs of the thermostat of the boiler can follow the requests of the others: see [Zone control](zones.md).

## Outputs

In *Settings → Outputs*, saved in the active control profile. They can be used together.

- **MQTT** is always active: the request is published on `<base>/relay`, whatever the switches below.
- ***Relay*** (entity *Relay output*, key `relay_enabled`): the relay follows the request. Off: its contact stays open (closed with the [inverted relay](#inverted-relay)).
- ***OpenTherm*** (entity *OpenTherm output*, key `opentherm_enabled`): the PID sends the flow temperature to a modulating boiler, see [OpenTherm](opentherm.md#opentherm-modulating-boilers).
- ***Radiator valves*** (entity *TRV output*, key `trv_enabled`): up to 6 Shelly BLU TRV valves over Bluetooth open as much as the PID asks, see [Radiator valves](valves.md).

| *OpenTherm* or *Radiator valves* | Algorithm | Relay and `<base>/relay` |
|---|---|---|
| off | *Hysteresis* or *PID*, as chosen | hysteresis around the setpoint, or pulses of the PID in the *PID cycle time* |
| on | always PID | ON from *Relay threshold* up |

***Relay threshold*** (0–100 %, key `relay_threshold`, default 0), shown with OpenTherm or the valves on: the PID output from which the relay switches on. It switches off 5 points below, so that a sensor with 0.1 °C steps does not make it chatter. 0 = any request (on from 1 %, off at 0.2 %). Use it for what must run only when the request is significant, such as the fans of a radiator. The boiler has no threshold: it heats with any request. Switching OpenTherm and the valves off leaves the algorithm on PID, and the relay goes back to the pulses.

In *Cooling* mode the relay and MQTT follow the request for cold, and OpenTherm keeps the heating of the boiler off.

In `<base>/state`: `relay` is the request, `relay_output` the relay contact, `demand` is `ON` while any output works (with OpenTherm the boiler can heat with the relay still below its threshold), `relay_enabled`, `opentherm_enabled` and `trv_enabled` are the switches. In Home Assistant *Relay* is the contact and *Output active* is `demand`.

**Updating from v1.14.0 or earlier**: the *Output* list becomes the two switches, in all three profiles.

| *Output* before | *Relay* | *OpenTherm* |
|---|---|---|
| *Relay*, *Relay + MQTT* | on | off |
| *MQTT* | off | off |
| *OpenTherm* | off | on |

With *Relay* and *OpenTherm* the `<base>/relay` topic stayed `OFF`; now it follows the request. **If an automation drives another device from that topic, for example a heat pump, check it before the update**: the `profile` field tells which control profile is active. The `output` field and key stay, with the words of before (`relay`, `mqtt`, `both`, `opentherm`); `relay` is read as `both`.

## Inverted relay

*Settings → Outputs → Inverted relay* (entity *Relay inverted*, MQTT key `relay_inverted`) inverts the logic of the contact:

- **off** (default): the contact closes when there is a heating / cooling request;
- **on**: the contact opens on request and stays closed without request. Use it for **normally open** zone valves (they close when powered) or for wiring on the normally closed contact.

The setting applies to all profiles and to every shutdown by the firmware: sensor fault, start-up, OTA update and restart leave the output in the "no request" state (with the inverted relay, coil energized). Only a power cut always de-energizes the relay; on the Shelly the thermal protection releases the coil in any case. *Relay*, *Output active*, the `relay` topic and the web UI always show the **request**, not the position of the contact. The `relay_inverted` substitution in the YAML is something else: it is for active-low relay modules and is chosen at build time; the two inversions add up.

**Setpoint maximum** (*Settings → Thermostat → Limits*, key `setpoint_max`, default 35 °C, up to 90 °C) is the upper limit of the setpoint and of the weekly schedule: higher values of the program are limited. Raising it, the thermostat can control a water temperature, for example that of a storage tank read from MQTT. A house can use several thermostats, each with its own source and profile; the *Cooling* mode switches the output on above the setpoint, useful for instance for a circulator that must start when the water is hot.
