# MQTT

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/mqtt.md)

Setup in *Settings → MQTT → MQTT broker*: enable, address (also `host:port` or `mqtt://host`; empty with the [built-in MQTT server](#built-in-mqtt-server-multi-zone) on in this thermostat = 127.0.0.1), port, user, password (write-only), security, hostname verification, client ID, topic prefix and name, publish interval. Changes are applied automatically after 2 s, without restarting.

Security:
- **None**: plain TCP (port 1883).
- **TLS (CA bundle)**: broker with a certificate from a public CA (Let's Encrypt, HiveMQ Cloud, …), port 8883.
- **TLS (custom CA)**: paste the PEM certificate of your own CA into `components/tstat/tstat_mqtt_ca.h` and rebuild.
- **TLS (insecure)**: encrypted but without verifying the server.

Every topic has the form `<Topic prefix>/<Topic name>/…`; below, `<base>` stands for `<Topic prefix>/<Topic name>` (shown in the web UI and in the *MQTT active prefix* entity).

- ***Topic prefix***: the root, with one or more levels (`home`, `building/flat1`). It is **the same on all the thermostats of one heating system**: [zone control](zones.md#topics) relies on it. Empty = `copernitherm`; `/` = no prefix.
- ***Topic name***: this thermostat, on one level. Empty = device name, different on every thermostat.

| *Topic prefix* | *Topic name* | State topic |
|---|---|---|
| empty | empty | `copernitherm/smart-thermostat-a1b2c3/state` |
| `building/flat1` | empty | `building/flat1/smart-thermostat-a1b2c3/state` |
| `home` | `boiler` | `home/boiler/state` |

**Updating from v1.13.5 or earlier**: the topics do not change. At that time one setting held prefix and name together, and an empty one meant `thermostat/<device-name>`: at the first start the update splits it, for example `home/boiler` into `home` and `boiler`, or writes `thermostat` if MQTT was in use with an empty prefix. To move to the new default, empty *Topic prefix* and change the topics in Node-RED and in the other devices; for what the old topics left on the broker see [Retained messages](#retained-messages).

**All published payloads are JSON objects** (in Node-RED a *json* node is enough, or *Output: a parsed JSON object* in the *mqtt in* node). Single-value topics use the same key and type as the matching field in `<base>/state`.

| Topic | Payload (example) |
|---|---|
| `<base>/status` | `{"status":"online"}` / `{"status":"offline"}` (last will) |
| `<base>/state` | all live values: `{"temperature":21.43,"humidity":45.2,"pressure":1013.2,"setpoint":21.0,"enabled":true,"mode":"heat","algorithm":"pid","relay":"ON","relay_output":"OFF","demand":"ON","profile":"heat_pump","output":"mqtt","relay_enabled":false,"opentherm_enabled":false,"trv_enabled":false,"status":"heating",...}` |
| `<base>/config` | all parameters (password excluded) |
| `<base>/temperature` | `{"temperature":21.43}` (`null` if not available) |
| `<base>/humidity` | `{"humidity":45.2}` |
| `<base>/pressure` | `{"pressure":1017.9,"pressure_sea_level":true,"pressure_source":"ecowitt_relative"}` (hPa; source: `local_absolute`, `local_sea_level`, `mqtt`, `mqtt_sea_level`, `ecowitt_relative`, `ecowitt_absolute`) |
| `<base>/setpoint` | `{"setpoint":21.0}` |
| `<base>/relay` | `{"relay":"ON"}`: heating / cooling request, always published, see [Outputs](control.md#outputs) |
| `<base>/profile` | `{"profile":"heat_pump","output":"mqtt","relay_enabled":false,"opentherm_enabled":false,"trv_enabled":false}` (`heat_pump` / `boiler` / `custom`) |
| `<base>/opentherm` | `{"opentherm":"ok","flow_setpoint":44.5,"boiler_temperature":43.8,"boiler_return":35.2,"boiler_modulation":37,"boiler_flame":true,"boiler_fault":false}`, see [OpenTherm](opentherm.md#opentherm-modulating-boilers) |
| `<base>/enabled` | `{"enabled":true}` |
| `<base>/mode` | `{"mode":"heat"}` |
| `<base>/algorithm` | `{"algorithm":"pid"}` |
| `<base>/status_text` | `{"status":"heating","status_text":"Heating"}` |
| `<base>/source` | `{"source":"ecowitt","source_selected":"ecowitt","fallback":false}` (`sht3x` / `mqtt` / `ecowitt`) |
| `<base>/fault` | `{"fault":false}` |
| `<base>/pid_output` | `{"pid_output":35.2}` |
| `<base>/schedule` | weekly schedule: `{"monday":"17.0,17.0,…,20.0",…,"sunday":"…"}` (24 values per day, hours 00…23) |
| `<base>/zone` | request of heat of a room, every 30 s and at every change; only with *Heat request to boiler* on. See [Zone control](zones.md#the-message-of-a-zone) |
| `<base>/event` | events: `{"event":"relay","state":"ON","relay_output":"OFF","demand":"ON","output":"mqtt","profile":"heat_pump",...}` (`state` = request), auto-tune results, thermal protection (Shelly), acknowledgements `{"event":"set","key":"setpoint","ok":true}` |
| `<base>/set/<key>` or `<base>/<key>/set` | writes one parameter: `21.5`, `"heat"`, `{"setpoint":21.5}` or `{"value":21.5}` |
| `<base>/set` | several parameters in one JSON object |

`<base>/state`, `<base>/status` and the single topics (`/relay`, `/temperature`, `/setpoint`, …) are published **at every change** and all repeated at the *Publish interval* (default 30 s); `/config` and `/schedule` at every change. On connecting to the broker and with the `refresh` command everything is published again. A thermostat silent for longer than the interval is not working: its `offline` message reaches only who was connected at that moment.

Changes in quick succession (for example + / − pressed several times, or the dial dragged) give **one** publication, 1.5 s after the last change; the relay instead is published the moment it switches. Messages leave at once and in the order they are generated, from a dedicated task. If a state topic changes again while its previous message is still waiting, for example on a slow network, only the latest value is sent: `<base>/relay` never delivers an old state after the new one. Events (`/event`) are all sent, one by one. `<base>/relay` and `<base>/event` use **QoS 1** (delivery confirmed by the broker), as does the online/offline status; the other topics QoS 0. The state topics (`<base>/mode`, `<base>/relay`, …) are **read-only**: commands always go to `/set`, and every command gets an acknowledgement on `<base>/event` (`"ok":true` or `false`).

Keys accepted by `set`: `setpoint`, `setpoint_max`, `enabled`, `mode` (heat/cool), `profile` (heat_pump/boiler/custom), `relay_enabled`, `opentherm_enabled`, `trv_enabled` (true/false), `relay_threshold` (0–100 %), `output` (relay/mqtt/both/opentherm: the two switches in one word), `flow_min`, `flow_max` (°C, OpenTherm), `ot_disabling_action` (disable_and_zero/zero_setpoint/disable), `ot_immergas_fix`, `ot_summer_winter_mode`, `ot_heating_state_as_summer_winter`, `ot_dhw_blocking`, `ot_ch2_always_enabled`, `ot_duplicate_heating_to_ch2`, `ot_sync_max_temp` (true/false), `ot_member_id`, `ot_master_flags` (0–255), `ot_max_modulation` (0–100, OpenTherm compatibility), `algorithm` (hysteresis/pid), `hysteresis`, `kp`, `ki`, `kd`, `pid_cycle_time`, `min_on_time`, `min_off_time`, `autotune` (start/stop), `autotune_rule`, `autotune_noise_band`, `autotune_max_rise`, `autotune_max_fall` (hours, 1–24), `autotune_cycles` (1–5), `sensor_source` (sht3x/mqtt/ecowitt), `sensor_topic`, `ecowitt_topic`, `ecowitt_sensor` (gateway/ch1…ch8/outdoor/tf_ch1…tf_ch8), `ecowitt_pressure` (relative/absolute), `ecowitt_http` (true/false), `ecowitt_http_port`, `sensor_timeout`, `sht_temp_offset`, `sht_hum_offset`, `mqtt_temp_offset`, `mqtt_hum_offset` (also used for Ecowitt), `altitude` (m), `sea_level_local`, `sea_level_mqtt` (true/false), `publish_interval`, `status_led` (true/false, also on the Shelly), `input_mode` (Shelly only: disabled/switch/button), `mqtt_enabled`, `mqtt_broker`, `mqtt_port`, `mqtt_username`, `mqtt_password`, `mqtt_client_id`, `topic_prefix`, `topic_name`, `mqtt_security` (none/tls_bundle/tls_ca/tls_insecure), `mqtt_verify_hostname`, `mqtt_server` (true/false), `mqtt_server_port`, `mqtt_server_username`, `mqtt_server_password`, `relay_inverted` (true/false), `zone_request`, `zone_control`, `zone_own_room` (true/false), `zone_name`, `zone_valve_time` (s), `setpoint_mode` (manual/schedule), `ntp_server`, `timezone`, `schedule_monday` … `schedule_sunday` (also `schedule_mon` … `schedule_sun`: 24 comma-separated values), `refresh`, `restart`, `factory_reset` (value `CONFIRM`). The state also contains `setpoint_mode`, `schedule_setpoint`, `schedule_override`, `zone_control`, `zones` and `zones_calling` (zones in the list and zones asking for heat). With [radiator valves](valves.md) it also contains `valves`, one object per valve: `{"name":"Window","address":"9C:64:A1:C0:3E:08","position":42,"battery":100,"temperature":24.8,"rssi":-54,"state":"ok"}`; `temperature` is measured next to the radiator, `state` is `ok`, `move`, `cal`, `wait`, `lost` (not reachable), `self` (the valve regulates itself) or `forget`.

```bash
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set/setpoint -m '{"setpoint":21.5}'
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/mode/set -m '{"mode":"cool"}'
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"mode":"cool","algorithm":"pid"}'
# external sensor (topic set in "MQTT sensor topic")
mosquitto_pub -t home/living/sensor -m '{"temperature": 21.37, "humidity": 48.2, "pressure": 1012.8}'
# Monday program and Schedule mode
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"schedule_monday":"17,17,17,17,17,17,20,20,20,19,19,19,19,19,19,19,20.5,20.5,20.5,20.5,20.5,20.5,20,17","setpoint_mode":"schedule"}'
# Ecowitt: external sensor CH1, relative pressure
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"sensor_source":"ecowitt","ecowitt_topic":"ecowitt/gw3000","ecowitt_sensor":"ch1","ecowitt_pressure":"relative"}'
```

## Retained messages

CoperniTherm does not use them: a client that connects receives every value within the *Publish interval*. Up to v1.14.0 the state topics could be retained, so a broker can still hold old values. At every connection the thermostat looks for them on **its own topics only**, the 18 from `status` to `schedule` in the table above, under its `<base>` and without wildcards, and deletes them. The topics of other devices and the commands are not touched. Who is connected at that moment receives an empty payload once on those topics, then every value again.

What a thermostat left under a prefix or a name no longer in use must be deleted by hand, for example:

```bash
mosquitto_sub -h <broker> -t 'thermostat/<device-name>/#' --retained-only --remove-retained -W 3
```

## Built-in MQTT server (multi-zone)

Many houses have no MQTT broker, and adding a Raspberry Pi with Mosquitto only for the thermostats is a complication nobody wants. This is why the firmware contains a small **MQTT broker**: it is switched on on **one** thermostat only (*Settings → MQTT → MQTT server*), and all the other devices connect to it.

```
Ecowitt gateway ──MQTT──►  thermostat A (MQTT server + client 127.0.0.1)
                              ▲            ▲
                thermostat B ─┘            └─ thermostat C … (up to 32 clients in all)
```

Setup:

1. **Thermostat with the server**: *MQTT server* on, port (default 1883), optional user and password (empty = anonymous access). In *MQTT broker*: *MQTT enabled* on and an **empty address**: the thermostat connects to itself (127.0.0.1), with the port and the credentials of the server. Writing `127.0.0.1` or `localhost` works too.
2. **Other thermostats**: *MQTT broker* = IP of the thermostat with the server, same port, user and password of the server if set. Each one has its own topic name, so they do not step on each other.
3. **Ecowitt gateway with MQTT** (GW1200, GW2000, GW3000 with a recent firmware): in the MQTT section of the gateway, host = IP of the thermostat with the server, port, topic (e.g. `ecowitt/gw3000`), interval shorter than the *Remote sensor timeout*. On all thermostats: source **Ecowitt**, the same *Ecowitt topic*, and each one its own sensor (CH1…CH8). If one boiler serves all the rooms, see [Zone control](zones.md).
4. **Gateway without MQTT** (GW1000, GW1100): *Customized* HTTP upload to the thermostat with the server, as described in [Ecowitt](sensors.md#ecowitt). The thermostat uses the data and **republishes** it on the broker on the *Ecowitt topic* (with the wildcards replaced by `http`: `ecowitt/#` → `ecowitt/http`), so it reaches the other thermostats too.

![MQTT server card](../img/mqtt_server.png)

The *MQTT server* card of the web UI shows the state, the list of connected clients (entities *MQTT server status* and *MQTT server clients*) and the values to set in the other devices. Node-RED, Home Assistant or MQTT Explorer can connect to the server as well.

Good to know:

- **Fixed address**: the other thermostats and the gateway find the server through its IP address. Make a **DHCP reservation** in the router for the thermostat with the server, once, at installation time.
- **A single central point**: if the thermostat with the server switches off or restarts, the others lose the Ecowitt data. After the *Remote sensor timeout* they do what they always do: the thermostats with an ENV III switch to the local sensor, the others keep the relay off (sensor fault). When the server comes back, everyone reconnects by itself. Put the server on the thermostat with the most reliable power supply.
- **Clients**: up to 32 (`mqtt_server_max_clients` under `tstat:` in the YAML, 1 to 32); the next one gets the "server unavailable" refusal. A client that reconnects with the same client ID takes the place of the old connection.
- **Memory**: a connected client takes about 1 KB of RAM. With less than 40 KB free the server accepts no new clients, and the *MQTT server* card says so; with less than 28 KB it sends the messages more slowly and disconnects the clients that do not read them. *Settings → System* shows the free memory, now and at its lowest since the start.
- **Protocol**: MQTT 3.1, 3.1.1 and 5; wildcards `+` and `#`, last will, keepalive enforced (connection closed and last will sent after 1.5 times the keepalive without traffic). Messages are delivered with **QoS 0**; QoS 1 and 2 publications are accepted and acknowledged. Persistent sessions (clean session = 0): the server remembers the subscriptions, not the messages. No TLS, shared subscriptions or topic aliases (MQTT 5).
- **No retained messages**: the retain flag is ignored and the message goes only to the clients connected at that moment, so nobody can fill the memory of the thermostat with stored messages. Who connects later receives each value at its next publication. Devices that rely on retained messages, such as those with the MQTT discovery of Home Assistant, need an ordinary broker (Mosquitto).
- **Limits per client**: 32 subscriptions and 6 KB for them, packets of 10 KB, client ID of 256 characters. A client that does not read the answers to its requests is no longer read either, until it does.
- **Slow clients**: if a client does not read its messages, the server slows down the publishers instead of piling up memory. If that client's queue has not moved after 8 s, it is disconnected.
- **Security**: the server listens on the whole local network. Without a user, anyone on the LAN can read and send commands to the thermostats, as already happens with the web UI without a password. With user and password, every client must authenticate.
- Changing port, user or password restarts the server and closes all connections, which come back by themselves within a few seconds.
