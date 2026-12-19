# OpenTherm (modulating boilers)

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/opentherm.md)

**OpenTherm** is a standard protocol, managed by the OpenTherm Association and **independent of the brand**: thermostat (master) and boiler (slave) exchange a message about once per second over **two wires without polarity**, the same ones that power the boiler side of the adapter. With the relay the boiler can only switch on and off, at the flow temperature set on the boiler; with OpenTherm the thermostat asks it for **the flow temperature** needed at that moment and the boiler modulates the flame. The result: fewer starts, cooler flow water and, with condensing boilers, a better efficiency. ON/OFF systems (heat pump with a contact, zone valves, boilers without OpenTherm) keep using the relay.

**Compatibility**: the boiler must have the OpenTherm interface (terminals marked *OT* or *OpenTherm* in the manual). Not all modulating boilers have it: several brands use their own bus, for example many Ariston, Chaffoteaux and Elco models (BridgeNet / BUS), Vaillant (eBUS), Bosch, Buderus and Junkers (EMS); with them OpenTherm does not work, or needs an OpenTherm interface sold by the manufacturer. The basic messages (flow temperature, heating enable, status, flame, fault) are mandatory for every OpenTherm boiler; the optional readings (return temperature, modulation) are missing on some boilers, and the related fields stay empty.

## Adapter and wiring

You need an OpenTherm adapter, for example the *OpenTherm Adapter* by Ihor Melnyk (two PC817 optocouplers: the boiler side is powered by the OpenTherm line, the thermostat side by the 3.3 V of the board) or a compatible one.

For the **Shelly 1 Gen3 and Gen4** this project has its own adapter board with the same circuit (v1.0 34 × 28.5 mm, v2.0 36.5 × 32 mm): it plugs straight into the 7-pin header and has a screw terminal for the two OpenTherm wires. KiCad files, Gerbers and the files for an assembled order at JLCPCB are in [`hardware/opentherm-adapter-shelly1`](../../hardware/opentherm-adapter-shelly1/). Both versions work on the bench and have not yet been tested with a real boiler; version 2.0 adds a Grove connector for the ENV III and other I²C modules.

| Adapter | Thermostat |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| IN | OpenTherm output (`opentherm_out_pin`) |
| OUT | OpenTherm input (`opentherm_in_pin`) |
| OT (2 wires) | OpenTherm terminals of the boiler, any polarity |

The connections are **crossed**: adapter OUT to the input of the thermostat, IN to the output. The pins of each board are in the [wiring](install.md#wiring-editable-in-substitutions) table; on the Shelly they are pins 1 (output), 3 (input), 4 (3.3 V) and 7 (GND) of the header.

**Safety**:
- the OpenTherm terminals of the boiler are low voltage, but on some boilers (mostly old ones) the room thermostat terminal carries 230 V: connect the adapter **only** to the OpenTherm terminals given in the manual;
- **Shelly**: with AC power the header is at mains voltage (see [Shelly 1 Gen3 version](hardware.md#shelly-1-gen3-version)). With the OpenTherm adapter the Shelly must be powered **from DC only**, by an isolated (SELV) supply: 12 V⎓ between +12V and L (⊥), or 24–48 V⎓ between N (+) and L (⊥). The optocouplers and the circuit board of the adapter are not a barrier designed for the mains, and the wires to the boiler must never be at live potential.

## How it works

1. *Settings → Thermostat → OpenTherm* on, in the profile that drives the boiler (for example *Boiler*). The algorithm switches to **PID** and stays there as long as OpenTherm is on; switching it off leaves the PID.
2. *Flow temperature minimum* / *maximum* (*Settings → Thermostat*, keys `flow_min` / `flow_max`, default 30 / 60 °C, shared by the three profiles): PID output 0 % = minimum, 100 % = maximum, in 0.1 °C steps. As a reference: about 40 °C maximum for floor heating (in any case within the limit of the screed), 60–70 °C for radiators. The limit set on the boiler applies as well.
3. Without heating demand (PID output below 0.2 %; it restarts above 1 %) the thermostat sends a flow setpoint of **0** and disables heating: the boiler stops (other ways to stop it: *Circuit disabling action* in [Boiler compatibility](boilers.md#boiler-compatibility)). The same with the thermostat off, sensor fault, firmware update, reset, thermal protection (Shelly) and in *Cooling* mode: here OpenTherm only tells the boiler not to heat, while the relay and MQTT follow the request for cold, for example for a heat pump and for fans.
4. The *Minimum on / off time* of the profile applies here too, to the heating enable; the *PID cycle time* is not used.
5. **Auto-tune**: the relay test switches the boiler on at the maximum flow temperature and off, then computes Kp / Ki / Kd. The parameters depend on the minimum–maximum range: if it is changed a lot, repeat the auto-tune.
6. **Domestic hot water**: stays managed by the boiler with its own settings (the thermostat always leaves it enabled).
7. **Relay**: if it is on too, it closes from *Relay threshold* up, and `<base>/relay` with it; see [Outputs](control.md#outputs). *Output active* and `demand` show that the boiler is asked for heat, even below the threshold. Do not wire the relay and OpenTherm to the same boiler terminals.

Without an adapter, or with OpenTherm off, the component keeps polling the line without an answer: no effect on the rest of the thermostat, and the log of the component is limited to errors (`logs: opentherm: ERROR`). A reading the boiler does not support (answer *Unknown-DataId* or *Data-Invalid*, or a flow temperature of 0 °C) is not published, so its field stays empty instead of showing a meaningless value; a reading the boiler never answers at all is left out after a few attempts, so that it cannot stop the other messages (see [Boiler compatibility](boilers.md#boiler-compatibility)). If the boiler stops answering for 30 s, flow, return, modulation, flame and fault become unknown (empty in the web UI, `unknown` in Home Assistant, `null` on MQTT) until it answers again, so old values are never shown as current.

## Status and readings

*Settings → OpenTherm boiler* (shown with OpenTherm on) and the Home Assistant entities:

| Entity | Content |
|---|---|
| *OpenTherm status* | `Not used`, `Boiler connected, not used by the control profile`, `Waiting for the boiler` (first minute after start), `No response from the boiler` (no answer for 30 s), `Boiler fault`, `Connected, flame on` / `Connected, flame off` |
| *Flow setpoint* | flow temperature requested by the thermostat (0 = heating off) |
| *Boiler flow temperature* / *Boiler return temperature* | flow and return measured by the boiler |
| *Boiler modulation* | modulation level of the flame (%) |
| *Boiler flame*, *Boiler heating*, *Boiler hot water*, *Boiler fault* | burner state, heating and hot water in progress, fault reported by the boiler |
| *Boiler maximum flow setpoint* | maximum flow temperature set on the boiler (OpenTherm ID 57), empty if the boiler does not report it |
| *OpenTherm notice* | what the boiler does differently from what it is asked: a flow setpoint it rejects or changes, a maximum below *Flow temperature maximum*, a reading it never answers (empty = nothing to report); also as a warning on the Home page |
| *OpenTherm requests*, *OpenTherm missed answers*, *OpenTherm longest status gap* | link counters since the last restart: requests sent, requests without an answer, longest gap between two status answers in the last minutes (normally about 1 s, empty until the boiler answers); disabled by default in Home Assistant |
| *Boiler member ID* | MemberID code reported by the boiler (OpenTherm ID 3); disabled by default in Home Assistant |

The Home page shows the flow temperature in the *Output* tile (`OpenTherm · flow 44.5 °C · flame on · relay off`) and a warning if the boiler does not answer or reports a fault; with a boiler fault the LED of the Shelly blinks fast.

MQTT: `<base>/state` contains the fields `opentherm` (`unused` / `connected_unused` / `waiting` / `no_response` / `fault` / `ok`), `flow_setpoint`, `boiler_temperature`, `boiler_return`, `boiler_modulation`, `boiler_flame`, `boiler_fault`, `boiler_max_setpoint`, `opentherm_notice`; the same go on `<base>/opentherm` at every change; `flow_setpoint` also in the `relay` event. Commands: `{"opentherm_enabled":true}`, `{"flow_min":30,"flow_max":55}`, and the compatibility options below (`{"ot_immergas_fix":true}`, …).

## OpenTherm boiler simulator (bench test)

To test the OpenTherm output without a boiler, `opentherm-boiler-sim.yaml` turns a second ESP32 into a **simulated OpenTherm boiler**: it answers the thermostat like a modulating boiler and shows every request in its web page and log. It is set up for an **M5Stack AtomS3 Lite**; with another ESP32 board, change the pins in `substitutions` and the board under `esp32:`. It needs no `secrets.yaml`: the WiFi is set from its hotspot, as for the thermostats.

Direct GPIO-to-GPIO connection, **no adapters** (both boards work at 3.3 V), with a 1 kΩ resistor in series on each wire:

| Thermostat | | Simulator |
|---|---|---|
| OpenTherm output (`opentherm_out_pin`) | → 1 kΩ → | G7 (`in_pin`) |
| OpenTherm input (`opentherm_in_pin`) | ← 1 kΩ ← | G8 (`out_pin`) |
| GND | — | GND |

With two AtomS3 Lite: G8 of the thermostat to G7 of the simulator, G7 of the thermostat to G8 of the simulator. The resistors protect the outputs if two pins ever drive the same wire, for example during start-up or with a pin configured wrongly. On the thermostat switch **OpenTherm** on (*Settings → Thermostat*); with OpenTherm off the thermostat still polls the boiler, with heating disabled.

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
