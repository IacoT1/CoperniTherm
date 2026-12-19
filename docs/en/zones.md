# Zone control

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/zones.md)

One thermostat per room and one boiler: every room has its own temperature and its own weekly schedule, and the boiler runs only while at least one room asks for heat. It suits underfloor heating with thermoelectric heads, zone valves and, in general, every system where each room has its own on/off valve.

```
room A: thermostat ──relay──► valve A ─┐
room B: thermostat ──relay──► valve B  ├─ MQTT ──► thermostat of the boiler ──relay / OpenTherm──► boiler
room C: thermostat ──relay──► valve C ─┘
```

## Setup

1. **MQTT**: all the thermostats on the same broker. Without one, switch on the [built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone) on the thermostat of the boiler: one device less that can fail. The *Topic prefix* must be the same on all of them, as it is by default: see [Topics](#topics).
2. **Thermostat of the boiler** (*Settings → Zones*): *Zone control* on. *Own room is a zone*, which appears with *Zone control*: on (default) if it also looks after a room, off if it only drives the boiler (it then needs no sensor). In the control profile switch on the output wired to the boiler (*Relay* or *OpenTherm*) and set its minimum on and off times, then switch *Thermostat* on from the Home page.
3. **Each room** (*Settings → Zones*): *Heat request to boiler* on, and a *Zone name*. *Relay* on, wired to the zone valve (*Inverted relay* for the normally open ones).
4. The *Zones* card of the thermostat of the boiler lists the rooms as they appear.

![Zones card](../img/zones.png)

## How it works

- The boiler starts when a zone has been asking for longer than the *Valve opening time* (default 180 s; thermoelectric heads take about 3 minutes), and goes on while any zone asks.
- The minimum on and off times of the thermostat of the boiler apply as usual.
- With **OpenTherm** the flow temperature follows the zone with the highest output, between *Flow temperature minimum* (0 %) and *maximum* (100 %). A room with the hysteresis counts as 100 % while it asks. The *Relay threshold* applies to the own room only: a zone that asks always switches the relay on.
- Only the zones in the same mode (heating or cooling) as the thermostat of the boiler count.
- With *Thermostat* off on the thermostat of the boiler, the boiler stays off for all the rooms.
- The auto-tune is not available on the thermostat of the boiler while zone control is on.

| Fault | What happens |
|---|---|
| A zone goes silent | after 2 minutes it does not count any more; the Home page shows which one |
| Sensor fault in a room | that room stops asking for heat |
| Sensor fault in the own room of the boiler | the Home page shows it; the other zones go on |
| MQTT server or network down | after 2 minutes only the own room counts, if it is a zone; otherwise the boiler goes off |
| The thermostat of the boiler restarts | relay off, then it follows the messages of the zones again |

Without network the boiler stays off: the frost protection is the one of the boiler.

## Advice

- **Bypass**: the system needs a hydraulic bypass, or a circuit without a valve, so that the pump never works against closed valves.
- **PID in the rooms**: use a *PID cycle time* of at least 30 minutes and a *Minimum on time* longer than the valve opening time (for example 300 s); with shorter pulses the boiler may never start. The hysteresis has no such limit.
- **How many**: the list holds 32 zones. The built-in MQTT server accepts 32 clients, so with the Ecowitt gateway and the thermostat of the boiler there is room for 30 remote zones, [memory](mqtt.md#built-in-mqtt-server-multi-zone) permitting.

Tested on the bench with three thermostats (M5 for the boiler, Shelly 1 Gen3 and Gen4 for the rooms), switching off a room and the MQTT server too; not yet on a heating system.

## Topics

**Same *Topic prefix*, same heating system.** Each room sends its message on `<Topic prefix>/<Topic name>/zone`, and the thermostat of the boiler hears all the names under its own prefix. The prefix can have any number of levels; the *Zones* card shows the topics in use.

| *Topic prefix* of boiler and rooms | The boiler hears |
|---|---|
| empty (default) | `copernitherm/+/zone` |
| `home` | `home/+/zone` |
| `building/flat1` | `building/flat1/+/zone` |

- **Two boilers on the same broker**: give each group its own prefix, for example `building/flat1` and `building/flat2`.
- **Updated and new thermostats together**: the ones updated from v1.13.5 or earlier keep their topics, so their prefix can be `thermostat` or your own. Write the same prefix on the new ones.
- A room with another prefix does not appear in the list, and the boiler does not heat for it.

## The message of a zone

Sent at every change of the request and anyway every 30 s. It is not retained: a thermostat that dies while asking for heat must not leave an old request in the broker.

```json
{"name":"Living room","demand":"ON","output":42.0,"mode":"heat","temperature":20.40,"setpoint":21.0}
```

Any other device can be a zone by publishing the same message on one of the topics heard by the boiler; only `demand` is required. An empty message removes the zone.
