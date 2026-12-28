# Hardware

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/hardware.md)

The Shelly versions, the ENV III on the Shelly, the table base for the Ecowitt sensor, the LEDs, power consumption and flash wear.

## Power consumption and self-heating

The firmware runs the CPU at full speed (ESPHome default) and the WiFi always on (`power_save_mode: none`): the board dissipates about 0.5 W. For correct readings:
- keep the ENV III outside the enclosure of the board, or anyway away from board, power supply and relay (the relay coil dissipates too);
- after at least one hour of operation compare with a reference thermometer and correct with *SHT3x temperature offset*.

To reduce consumption and heat you can add `cpu_frequency: 160MHz` under `esp32:` and `power_save_mode: light` under `wifi:`.

## Shelly 1 Gen3 version

**Verified parameters**: the Shelly 1 Gen3 uses the **ESP-Shelly-C38F module, i.e. an ESP32-C3** (single RISC-V core at 160 MHz, 8 MB flash), not an ESP32-C6: the C6 is used by the Gen4, which has the same header but different GPIOs and its own file, see [Shelly 1 Gen4 version](#shelly-1-gen4-version). This configuration therefore applies only to the Gen3. The pins are correct: relay GPIO5, SW input GPIO10, button GPIO4 (active low). There is also the internal NTC on GPIO3 (10 kΩ, B 3350), used for the thermal protection. The red LED is on GPIO19, on when low: it shows the state with the blink patterns of [Status LED (Shelly)](#status-led-shelly).

7-pin header on the back (verified with probe firmwares, driving and reading each pin):

| Pin | Label | GPIO |
|---|---|---|
| 1 | ESP_DBG_UART | GPIO6 |
| 2 | U0TXD | GPIO21 (Grove SDA on the adapter v2.0) |
| 3 | U0RXD | GPIO20 |
| 4 | +3.3_ESP | 3.3 V supply |
| 5 | RESET | EN |
| 6 | GPIO0 | GPIO9 (boot pin of the C3: to GND at power-on = download mode; Grove SCL on the adapter v2.0) |
| 7 | GND | ground |

**Power supply**: to use this header (OpenTherm adapter, ENV III) power the Shelly from an isolated DC supply (SELV), with the mains disconnected: 12 V⎓ between +12V and L (⊥), or 24–48 V⎓ between N (+) and L (⊥), as printed on the case. The ground of the electronics is the L terminal: on a Shelly powered from the mains the header, and everything connected to it, is live.

The OpenTherm adapter uses pins 1 (output, GPIO6), 3 (input, GPIO20), 4 (3.3 V) and 7 (GND); see [OpenTherm](opentherm.md#opentherm-modulating-boilers). Pin 3 is also the serial receive line, so the firmware does not write the log to the serial port (`logger: baud_rate: 0`): read the log from the web UI, from Home Assistant or with `esphome logs` over the network. Flashing from the header still works with the adapter **disconnected**: the boot pin (6) to GND at power-on starts the bootloader of the C3, which uses pins 2 and 3 whatever the firmware.

### ENV III on the Shelly (adapter v2.0)

Version 2.0 of the [OpenTherm adapter](../../hardware/opentherm-adapter-shelly1/) has a **Grove connector** wired to header pins 2 (SDA), 6 (SCL), 4 (3.3 V) and 7 (GND): the M5Stack ENV III plugs in with its own cable. Both Shelly firmwares include it (I²C on GPIO21 and GPIO9 on the Gen3, GPIO16 and GPIO9 on the Gen4), with no changes to the YAML.

- As soon as the sensor delivers data, *ENV III (SHT30 + QMP6988)* appears among the options of *Settings → Sensor*, together with its offsets and the *Sea-level pressure: ENV III* switch. With MQTT or Ecowitt selected, it is also the backup sensor when the remote data stops arriving, as on the other versions.
- Without a sensor connected nothing changes: the option stays hidden, and the log shows at start-up that no I²C device was found and that the SHT3x and QMP6988 are marked as failed. This is harmless.
- GPIO9 is the boot pin: the pull-ups of the ENV III keep it high, as a normal start needs. A Grove module that pulled SCL low at power-on would stop the Shelly from starting.
- Other 3.3 V I²C Grove modules can be added to the YAML, on the `bus_i2c` bus.
- The adapter v1.0 has no Grove connector (pins 2 and 6 are not connected).

**Flashing**: the first time from the 1.27 mm serial header (3.3 V, GND, TX, RX and the boot pin to GND at power-on; pinout in the ESPHome devices database and in the Shelly knowledge base), with the Shelly **disconnected from the mains** and powered by the 3.3 V of the USB-serial adapter; afterwards updates go over the air. It is wise to back up the original firmware first (`esptool.py --chip esp32c3 read_flash 0 0x800000 shelly1g3-backup.bin`).

**Do not damage the header**: inside the Shelly the header is a 1.27 mm female socket made for the 0.4 mm square pins of a standard 1.27 mm pin header. Flash it with such a header (or a ready-made 1.27 mm cable), **never with solid wires or needles**: the 0.5 mm conductors of a network cable, often suggested for this, spread the contacts for good. Afterwards a 0.4 mm pin no longer holds, and the OpenTherm adapter or the Shelly Add-on will not make reliable contact. This happened on the two Shelly devices used to develop this project.

**Programming adapter**: a small adapter board from 1.27 to 2.54 mm pitch (sold as `XH2.54-1.27-2`), with a straight 7-pin 1.27 mm header that goes into the socket of the Shelly and an 8-pin 2.54 mm header for jumper wires: pins 1–7 are pins 1–7 of the Shelly, and a solder bridge joins pins 7 and 8 (GND on both). A jumper on pins 6 and 7 holds the boot pin at GND.

![Programming adapter: the board with the jumper, the connection to a USB-serial adapter, the jumper removed after the installation](../img/shelly_programming_adapter.jpg)

| Adapter (Shelly pin) | USB-serial adapter |
|---|---|
| 2 (U0TXD) | RX |
| 3 (U0RXD) | TX |
| 4 (3.3 V) | VCC, set to 3.3 V |
| 8 (GND) | GND |

The USB-serial adapter gives 3.3 V from a regulator of its own, at least 250 mA: with a DSD TECH SH-U09C5 (FT232RL) the Shelly is flashed and then runs on the bench with WiFi on, with no other supply.

1. Jumper on pins 6–7, then plug in the USB: the Shelly starts in download mode.
2. [Installation page](https://iacot1.github.io/CoperniTherm/) → *Install on Shelly 1 Gen3* (or *Gen4*), on a computer; the first time tick *Erase device*. It takes about two minutes.
3. Unplug the USB, remove the jumper, plug it in again: CoperniTherm starts and opens its hotspot.
4. [First setup](install.md#first-setup): the WiFi from the hotspot.

From the command line: `esphome run thermostat-shelly1g3.yaml`, choosing the serial port. The hotspot is called `thermostat-shelly1g3-xxxxxx`.

Differences from the other versions:
- *Temperature source*: **MQTT (JSON)** and **Ecowitt**, plus the **ENV III** when it is connected to the [adapter v2.0](#env-iii-on-the-shelly-adapter-v20). Without data within the timeout the relay goes OFF, unless the ENV III is delivering data. With the HTTP receiver, the Shelly and the Ecowitt gateway are all you need: no broker and no home automation server.
- **SW input** (*Switch input mode*): *Disabled*, *On/off switch* (closed = thermostat on, open = off) or *Push button (toggle)* (each press switches on/off). The input acts on changes of state, so the web UI and Home Assistant can always change the state until the next change. The state read is shown in *Settings → Outputs → Input and protection → Switch input* even with the input *Disabled*. The switch goes between SW and the L (⊥) terminal, as printed on the case: with AC power that is the live wire, with DC the ground. With AC power the SW input gives one pulse per half-wave: the filter treats it as closed at the first pulse and as open after 100 ms without pulses (with DC it works as a debounce). If the input looks inverted, set `switch_input_inverted: "true"`.
- **Thermal protection**: entities *Device temperature* (internal NTC) and *Overheat*. Above 75 °C the relay is forced OFF (state *Overheat protection*, banner in the web UI, MQTT event `{"event":"overheat","state":"ON",...}`); it goes back to normal below 65 °C. The thresholds are `overheat_trip_c` / `overheat_reset_c`. The NTC calibration is approximate (values from the ESPHome database).
- **Red LED** with a different blink pattern for each state, see [Status LED (Shelly)](#status-led-shelly); it can be switched off with *Status LED*.
- The relay of the Shelly 1 Gen3 is a **dry contact** (terminals O and I): suitable for the "room thermostat" contact of boilers and heat pumps. Respect the rating printed on the device.

## Shelly 1 Gen4 version

The Shelly 1 Gen4 uses the **ESP-Shelly-C68F module, i.e. an ESP32-C6** (single RISC-V core at 160 MHz, 8 MB flash) and has its own file, `thermostat-shelly1g4.yaml`. Everything in the [Shelly 1 Gen3 version](#shelly-1-gen3-version) section applies, except the chip, the pins and the thermal protection. The pins were measured on the device with a probe firmware written for the purpose (`tools/shelly1g4-probe.yaml`: it opens its own hotspot and accepts new firmware from its web page, so the header wires are needed only for the first flash): relay GPIO5, SW input GPIO10, button GPIO4 (active low), LED GPIO15 (on when low). GPIO4, GPIO5 and GPIO15 are strapping pins of the C6; the Shelly design uses them, so the ESPHome warnings about them are switched off in the file.

7-pin header on the back, same physical layout as on the Gen3 (verified with the probe firmware, reading each pin):

| Pin | Function | GPIO |
|---|---|---|
| 1 | OpenTherm output (→ adapter IN) | GPIO18 |
| 2 | U0TXD, Grove SDA (adapter v2.0) | GPIO16 |
| 3 | U0RXD, OpenTherm input (← adapter OUT) | GPIO17 |
| 4 | +3.3 V supply | — |
| 5 | RESET | EN |
| 6 | boot pin, Grove SCL (adapter v2.0) | GPIO9 (to GND at power-on = download mode) |
| 7 | GND | ground |

Differences from the Gen3:
- **Thermal protection** on the temperature sensor inside the ESP32-C6 instead of an NTC: entity *Device temperature*. The chip runs about 20 °C above the air around it (about 42 °C on the bench at rest), so the thresholds are higher: relay forced OFF at 85 °C, back to normal below 75 °C (`overheat_trip_c` / `overheat_reset_c`).
- **Flashing**: same rules and same safety as the Gen3 (header not isolated from the mains, flash only with the mains disconnected). Backup of the original firmware: `esptool.py --chip esp32c6 read_flash 0 0x800000 shelly1g4-backup.bin`. First flash: `esphome run thermostat-shelly1g4.yaml`, or the *Factory format* image from the ESPHome dashboard; the hotspot is called `thermostat-shelly1g4-xxxxxx`. The API key is `api_encryption_key_shelly`, the same as the Gen3.
- **OpenTherm**: header pins 1 (output, GPIO18) and 3 (input, GPIO17); as on the Gen3, pin 3 is also the serial receive line, so the log is read over the network. The [adapter board](../../hardware/opentherm-adapter-shelly1/) of this project fits both the Gen3 and the Gen4; on the v2.0 the ENV III uses pins 2 (GPIO16) and 6 (GPIO9), see [ENV III on the Shelly](#env-iii-on-the-shelly-adapter-v20).

## Table base for the Ecowitt sensor

A 3D-printed stand for the Ecowitt WN31 (WH31), so the room sensor stands on any table and goes with you from room to room: files and printing notes in [`hardware/sensor-base-wn31`](../../hardware/sensor-base-wn31/).

## Logs and flash wear

Logs are never written to the flash: they go only to the USB port, to the web UI (*Settings → System → Logs*, kept in the browser, each line with the time it arrived) and to the Home Assistant/ESPHome logs while someone opens them. The flash (NVS partition) holds only the settings and the WiFi credentials, and to make it last:

- a setting is written only when its value changes, never on a mere repeat;
- the changes are gathered and written at most once every **10 minutes** (`preferences: flash_write_interval: 10min`; ESPHome's default is 1 minute): a value changed several times in that time, for example the setpoint moved with the dial, is written once;
- a restart, a firmware update or the *Restart* button write the pending changes at once, so only a power cut within 10 minutes of a change can lose it;
- the boot-loop counter of the safe mode is kept in RTC memory (`safe_mode: storage: rtc`) instead of being written to the flash at every boot;
- NVS spreads the writes over the sectors of its partition (wear levelling);
- sensor readings, relay state, LED, OpenTherm values and counters, notices and everything published on MQTT stay in RAM.

The OpenTherm link counters (*OpenTherm requests*, *OpenTherm missed answers*, *OpenTherm longest status gap*, *Boiler member ID*) are published at most once a minute and only when they change; in Home Assistant they are **disabled by default**, so that its recorder does not keep writing them to the disk (often an SD card) unless you enable them. The web UI always shows them.

## Diagnostic LED (ESP32-S3 and M5)

The LED can be switched off completely with the *Status LED* switch (Settings → System, or from Home Assistant, or with `set/status_led`). A factory reset switches it on again, so the setup hotspot stays recognizable.

| Color | Meaning |
|---|---|
| Steady red | hotspot / captive portal active (WiFi setup) |
| Red alternating with purple | hotspot active and sensors faulty |
| Blinking blue | WiFi connecting, or network lost |
| Green | PID control (full = relay ON, dimmed = relay OFF) |
| Cyan | hysteresis control (full = relay ON, dimmed = relay OFF) |
| Purple | no temperature data, neither from the remote source nor from the ENV III, relay OFF |
| Orange flash every 3 s | MQTT / Ecowitt selected but timed out: ENV III in use |
| Yellow flash every 3 s | MQTT broker configured but not reachable |
| Green / yellow alternating | PID auto-tune running |
| Dim white | thermostat off (standby) |
| Fast blue / white | firmware update in progress |
| Blinking white → steady | reset button held → factory reset |

## Status LED (Shelly)

The Shelly has a single LED (red on the Gen3): the states differ in rhythm. From top to bottom, the first one that applies wins.

| LED | Meaning |
|---|---|
| Steady on, while the device restarts | factory reset in progress |
| Very fast blinking (8 per second) | Shelly button held: after 5 s the factory reset starts |
| Fast blinking (4 per second) | firmware update in progress |
| Quick blinking (2 per second) | fault: no temperature data (remote source timed out) or internal overheating (NTC on the Gen3, chip temperature on the Gen4), with the output forced OFF; or, with the OpenTherm output, a fault reported by the boiler |
| Slow blinking (1 per second) | hotspot / captive portal active (WiFi setup) |
| One short flash every 2 s | WiFi connecting, or network lost (control continues) |
| Off | thermostat off, no heating request, or waiting for the first data after start |
| Steady on | heating / cooling request: relay closed or, with OpenTherm, boiler enabled |
| 3 pulses every 3 s | PID auto-tune running |
| 2 pulses every 3 s | MQTT broker configured but not reachable |

The pulses of the last two rows are short flashes when the LED is off and short interruptions when it is on, so they show in both cases. The *Status LED* switch (Settings → System, Home Assistant or `set/status_led`) switches the LED off completely; a factory reset switches it on again, so the setup hotspot stays recognizable.
