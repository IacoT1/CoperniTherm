# Temperature sources

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/sensors.md)

Atmospheric pressure and the Ecowitt gateway as a temperature source.

## Atmospheric pressure

The QMP6988 measures the **absolute** pressure, i.e. the real one at the installation altitude. Weather reports and many stations (for instance the relative value of the Ecowitt) give instead the pressure **reduced to sea level**, higher by about 1 hPa every 8 m of altitude. To get comparable values:

1. set *Altitude* to the altitude of the installation;
2. switch on *Sea-level pressure: ENV III* to reduce the pressure of the local sensor;
3. switch on *Sea-level pressure: MQTT JSON* only if the external sensor sends the absolute pressure; leave it off if it already sends the sea-level one.

With the **Ecowitt** source no reduction is needed: the gateway sends both values and *Ecowitt pressure* chooses which one to use (*Relative* = `baromrelin`, already at sea level according to the gateway calibration; *Absolute* = `baromabsin`).

The value in use and where it comes from are shown in the *Pressure* tile of the Home page and in *Settings → Sensor → Live readings → Pressure in use* (entity *Pressure source*: for example `Ecowitt, relative`, `MQTT, sea level (639 m)`, `ENV III, absolute`). With a *Sea-level* switch on but *Altitude* = 0 m the reduction changes nothing: the web UI says so and *Pressure source* shows `altitude 0 m: not reduced`. If the remote source sends no pressure, the ENV III one is used, with its *Sea-level pressure: ENV III* switch. Changing the Ecowitt *Relative / Absolute* setting takes effect at once, without waiting for the next message of the gateway.

The reduction uses the international standard atmosphere: p₀ = p · (1 − 0.0065·h / 288.15)^−5.25588. It depends only on the altitude, not on the measured temperature, which in a thermostat is the indoor one. The direct sensor values (*Live readings*, entities *QMP6988 pressure* and *MQTT sensor pressure*) always stay as measured, without corrections.

## Ecowitt

The gateway sends the data with the *Ecowitt* protocol of the **Customized** section: **not JSON**, but a `key=value&key=value…` string in imperial units, over HTTP POST or, on recent models, over MQTT. Example (GW3000):

```
stationtype=GW3000A_V1.2.5&…&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&…&temp1f=45.86&humidity1=69&…&model=GW3000A&interval=0
```

Setup in the thermostat (*Settings → Sensor*):
1. *Temperature source* = **Ecowitt**;
2. *Ecowitt temperature sensor*: **Gateway** (`tempinf`/`humidityin`, internal sensor of the gateway), **External CH1…CH8** (`temp1f`…`temp8f` / `humidity1`…`humidity8`, WN31/WH31 sensors), **Outdoor array** (`tempf`/`humidity`, outdoor station), **WN34 CH1…CH8** (`tf_ch1`…`tf_ch8`, temperature-only probes, for example on the flow pipe or in a storage tank; no humidity);
3. *Ecowitt pressure*: **Relative** (`baromrelin`) or **Absolute** (`baromabsin`);
4. how the data arrives, either:
   - **HTTP, no broker** (recommended if you do not already have MQTT): *HTTP receiver* on (default) and *HTTP port* (default 8080; port 80 belongs to the web UI). In the web UI of the gateway, *Weather Services → Customized* (in the WS View app: *DIY Upload Servers → Customized*): **Enable**, *Protocol Type Same As* **Ecowitt**, *Server IP / Hostname* = IP of the thermostat, any *Path* (e.g. `/data/report/`), *Port* = the port of the thermostat, *Upload Interval* shorter than the *Remote sensor timeout* (e.g. 60 s with the default timeout of 120 s). The web UI of the thermostat shows these values ready to copy, and the state of the receiver (entity *Ecowitt HTTP status*). Opening `http://<thermostat IP>:8080/` in a browser shows a small JSON page with the number of messages received;
   - **MQTT**: *Ecowitt topic* = the topic set in the MQTT settings of the gateway (wildcards `+` and `#` allowed).

   On the GW3000 (and the other recent models) Ecowitt HTTP, Wunderground and MQTT are alternatives of the **same** *Customized* section: the gateway uses one **or** the other. The same slot is also used by the Ecowitt integration of Home Assistant. With several thermostats reading the same gateway you therefore need MQTT (one sender, many readers); with a single thermostat HTTP is enough. If the house has no broker, one of the thermostats can be it: see [Built-in MQTT server](mqtt.md#built-in-mqtt-server-multi-zone), which also forwards to the others the data of gateways that send only over HTTP.

The *Upload Interval* of the gateway must be shorter than the *Remote sensor timeout* (default 120 s), otherwise the data expires between two uploads.

A WN31/WH31 on a table measures the room you are in, and comes with you when you change room: a 3D-printed base is in [`hardware/sensor-base-wn31`](../../hardware/sensor-base-wn31/).

Conversions: °C = (°F − 32) · 5/9; hPa = inHg · 33.8639 (the Ecowitt pressure is in **inches of mercury**, not mmHg: 30.059 inHg = 1017.9 hPa). With the example payload: gateway 23.70 °C, CH1 7.70 °C, relative 1017.9 hPa, absolute 943.1 hPa (the difference corresponds to about 640 m of altitude). The received values are shown in *Live readings* and in the diagnostic entities *Ecowitt temperature / humidity / pressure*. The chosen channel must be present in the message: if it is missing (sensor not paired, or flat battery) the value is treated as absent and the timeout applies; the log shows a warning every 5 minutes.

The format is the same for all gateways and consoles: it is the Ecowitt protocol, with the same keys and units on every model. Only the fields present change (paired sensors, `PASSKEY` at the beginning on some firmwares, diagnostic fields such as `heap` or `runtime`), and they are ignored. **Native** MQTT, however, is not available on every model: it is on recent gateways (GW1200, GW2000, GW3000) with an updated firmware. Older models (e.g. GW1000, GW1100) can only send over HTTP, which the thermostat now receives directly. The parser also accepts JSON payloads on the same topic as the MQTT sensor, so the two sources can coexist.
