# Radiator valves

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/valves.md)

A thermostat drives up to **6 Shelly BLU TRV** valves over Bluetooth, with no gateway and no cloud: the valves of the room whose temperature it reads. They open as much as the PID asks, so every radiator gives the heat that the room needs.

![The valves of a room](../img/valves.png)

## Set up

1. *Settings → Valves*: put the valve in Bluetooth pairing mode (see Shelly's instructions), then press **Pair**. A valve already on its radiator can be paired too.
2. Give every valve a name: with several valves in one room it tells them apart.
3. *Settings → Outputs*: switch on **Radiator valves**, which stays off while no valve is paired. The algorithm becomes the PID, as with OpenTherm.

If a PIN was set on the valve with the Shelly app, the page asks for it. If the valve refuses the pairing, reset it to factory settings following Shelly's instructions, then pair it again.

## How they move

- The opening is the PID output of this room, 0–100 %.
- A new opening goes **at most once per *PID cycle time*** (default 10 min), and changes smaller than 3 % are not sent: the motor runs on batteries. Closed and fully open go at once.
- Every command is checked by reading the valve again. A valve moved by hand gets its position back within 30 minutes.
- Thermostat off, or no room temperature: the valves close.
- *Radiator valves* off: the valves regulate themselves again. **Forget** does the same before removing a valve.
- With [zone control](zones.md) the valves follow the room of their thermostat, never the requests of the other zones.

The relay can work with the valves from its *Relay threshold*, for example for the pump or the boiler; see [Outputs](control.md#outputs).

## The page

For every valve: position, battery, signal, and the temperature that it measures next to the radiator, with the temperature of the room and the difference. Next to a warm radiator a valve reads more than the room, so its temperature is never used to regulate. *Calibrate* runs the calibration of the valve; the button stays busy until it ends. A valve that does not answer is shown as *not reachable*, also on the home page; CoperniTherm tries again by itself, less and less often.

## Notes

- Bluetooth runs only while there are valves to drive or to pair.
- **Shelly 1 Gen3**: keep the valves and the [built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone) on different thermostats; the memory of the Gen3 is not enough for both. The Gen4 has room for both.
- A firmware without Bluetooth: remove the line `valves: !include valves.yaml` from the YAML file and build it.
- A valve with firmware older than 1.3.2 is better updated with the Shelly app before pairing it: in this mode it would run down its batteries.
- MQTT: `<base>/state` has `trv_enabled` and `valves`, and `set` accepts `trv_enabled`; see [MQTT](mqtt.md).
- How it was tested: [Verification](development.md#verification).
