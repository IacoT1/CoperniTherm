# Connect your boiler

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/try-your-boiler.md)

Two wires, one switch in the settings, half an hour in all. The protocol has been verified message by message with the [boiler simulator](opentherm.md#opentherm-boiler-simulator-bench-test); for the boilers with habits of their own there are the [compatibility options](boilers.md).

## What you need

- an OpenTherm boiler: terminals marked *OT* or *OpenTherm* in its manual ([which boilers](opentherm.md#opentherm-modulating-boilers));
- a CoperniTherm thermostat (ESP32-S3, M5, Shelly 1 Gen3 or Gen4) with the [latest firmware](install.md#ready-made-firmware);
- an OpenTherm adapter: the *OpenTherm Adapter* by Ihor Melnyk or a compatible one, or the [adapter board](../../hardware/opentherm-adapter-shelly1/) of this project for the Shelly.

## Before connecting

- Connect the adapter **only** to the OpenTherm terminals given in the boiler manual: on some boilers, mostly old ones, the room thermostat terminal carries 230 V.
- A **Shelly** with the adapter is powered at 12 V DC ([power supply](hardware.md#shelly-1-gen3-version)).

## Connect and set up

1. Connect the adapter to the thermostat ([wiring table](opentherm.md#adapter-and-wiring)) and its two OT wires to the boiler, in any polarity.
2. In *Settings → Outputs*, switch **OpenTherm** on in the active control profile, and *Flow temperature minimum* / *maximum* for your system (about 40 °C maximum for floor heating, 60–70 °C for radiators).
3. Leave every *Boiler compatibility* option **off**: first see how the boiler behaves with the defaults.

## What to check

In *Settings → Outputs → OpenTherm boiler*:

| What | Good sign |
|---|---|
| *Status* | `Connected, flame on` or `Connected, flame off` within a minute |
| *Flow / return*, *Modulation* | values from the boiler (a reading the boiler does not report stays empty) |
| *Link* | few *missed* answers; longest status gap about 1 s |
| *OpenTherm notice* | empty |

Then raise the setpoint 2 °C above the room temperature and wait for the flame; lower it below the room temperature and check that the boiler stops.

## If something does not work

If the boiler answers but does not heat, stops its pump at once, or a notice appears, [Before changing anything](boilers.md#before-changing-anything) lists what to try, one option at a time, and the settings other users found for their boiler.

## Add your boiler to the list

Open the [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose) form: brand and model of the boiler, its control board and firmware if known, the adapter, the status, the *Link* line, the notice, the options changed ("none" is a fine answer) and a few lines of log. "It works with the defaults" is a precious report too.
