# Try it with your boiler

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/try-your-boiler.md)

CoperniTherm drives OpenTherm boilers, but so far it has been tested only against a boiler simulator. A test with your boiler takes about half an hour, and its report is the most useful help the project can get, also when everything simply works.

## What you need

- an OpenTherm boiler: terminals marked *OT* or *OpenTherm* in its manual ([which boilers](opentherm.md#opentherm-modulating-boilers));
- a CoperniTherm thermostat (ESP32-S3, M5, Shelly 1 Gen3 or Gen4) with firmware 1.13.3 or later;
- an OpenTherm adapter: the *OpenTherm Adapter* by Ihor Melnyk or a compatible one, or the [adapter board](../../hardware/opentherm-adapter-shelly1/) of this project for the Shelly.

## Safety first

- Connect the adapter **only** to the OpenTherm terminals given in the boiler manual: on some boilers, mostly old ones, the room thermostat terminal carries 230 V.
- **Shelly with the adapter**: power it only from an isolated (SELV) DC supply, never from the mains ([details](opentherm.md#adapter-and-wiring)). Flash it with the mains disconnected and the adapter removed.

## Connect and set up

1. Connect the adapter to the thermostat ([wiring table](opentherm.md#adapter-and-wiring)) and its two OT wires to the boiler, in any polarity.
2. In *Settings → Thermostat*, set **Output = OpenTherm** in the active control profile, and *Flow temperature minimum* / *maximum* for your system (about 40 °C maximum for floor heating, 60–70 °C for radiators).
3. Leave every *Boiler compatibility* option **off**: first see how the boiler behaves with the defaults.

## What to check

In *Settings → OpenTherm boiler*:

| What | Good sign |
|---|---|
| *Status* | `Connected, flame on` or `Connected, flame off` within a minute |
| *Flow / return*, *Modulation* | values from the boiler (a reading the boiler does not report stays empty) |
| *Link* | few *missed* answers; longest status gap about 1 s |
| *OpenTherm notice* | empty |

Then raise the setpoint 2 °C above the room temperature and wait for the flame; lower it below the room temperature and check that the boiler stops.

## If something does not work

If the boiler answers but does not heat, stops its pump at once, or a notice appears, [Before changing anything](boilers.md#before-changing-anything) lists what to try, one option at a time, and the settings other users found for their boiler.

## Send the report

Open the [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose) form: brand and model of the boiler, its control board and firmware if known, the adapter, the status, the *Link* line, the notice, the options changed ("none" is a fine answer) and a few lines of log. "It works with the defaults" is a precious report too.
