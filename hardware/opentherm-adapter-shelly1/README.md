# OpenTherm adapter for Shelly 1 Gen3 / Gen4

A small board that connects a Shelly 1 Gen3 or Gen4 running CoperniTherm ([`thermostat-shelly1g3.yaml`](../../thermostat-shelly1g3.yaml), [`thermostat-shelly1g4.yaml`](../../thermostat-shelly1g4.yaml)) to the two-wire OpenTherm line of a boiler. It plugs into the 7-pin header on the back of the Shelly and has a screw terminal for the two OpenTherm wires. Version 2.0 adds a **Grove connector**: the M5Stack ENV III, and other 3.3 V I²C Grove modules, can be used on the Shelly as well.

| | [v1.0](v1.0/) | [v2.0](v2.0/) |
|---|---|---|
| Status | **works**: assembled boards tested on the bench (December 2026), not yet on a real boiler | **works**: assembled boards tested on the bench (December 2026) on a Shelly 1 Gen3 and a Gen4, with the ENV III; not yet on a real boiler |
| OpenTherm | yes | yes, same circuit |
| Grove connector (I²C) | — | yes: ENV III and other 3.3 V I²C modules |
| Polarity-free input | DF10S bridge rectifier | two BAV99 dual diodes (same bridge, smaller) |
| Size | 34 × 28.5 mm | 36.5 × 32 mm |

Reports on real boilers, good or bad, are welcome: see [Contributing](../../docs/en/development.md#contributing).

<p><img src="v1.0/docs/photo_shelly1g4_perspective.jpg" width="320" alt="v1.0 on a Shelly 1 Gen4"> <img src="v1.0/docs/photo_shelly1g4_top.jpg" width="320" alt="v1.0 on a Shelly 1 Gen4, top view"> <img src="v1.0/docs/photo_shelly1g4_side.jpg" width="320" alt="v1.0 on a Shelly 1 Gen4, side view"></p>
<p><img src="v2.0/docs/photo_shelly1g4_env3.jpg" width="320" alt="v2.0 on a Shelly 1 Gen4 with the ENV III"> <img src="v2.0/docs/photo_board_env3.jpg" width="320" alt="v2.0 with the ENV III"> <img src="v2.0/docs/photo_board.jpg" width="320" alt="v2.0, top view"></p>
<p><img src="v2.0/docs/photo_shelly1g3_g4.jpg" width="640" alt="v2.0 on a Shelly 1 Gen3 (left) and a Shelly 1 Gen4 (right)"></p>
<p><img src="v2.0/docs/board_top.png" width="480" alt="v2.0 top side render"> <img src="v2.0/docs/board_bottom.png" width="480" alt="v2.0 bottom side render"></p>

## Circuit

The OpenTherm part is the *OpenTherm Adapter* by [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), redrawn in KiCad with SMD parts. Schematics: [`v1.0/docs/OpenTherm_Shelly1_schematic.pdf`](v1.0/docs/OpenTherm_Shelly1_schematic.pdf), [`v2.0/docs/OpenTherm_Shelly1_schematic.pdf`](v2.0/docs/OpenTherm_Shelly1_schematic.pdf).

- Two optocouplers (EL817, equivalent to the PC817) separate the boiler line from the Shelly: one carries the requests of the thermostat to the line, the other brings the answers of the boiler back.
- The bridge on the line input makes the OpenTherm pair polarity-free, as the OpenTherm specification requires: a DF10S on v1.0, two BAV99 (two diodes each) on v2.0.
- The boiler side is powered by the OpenTherm line itself; the Shelly side by the 3.3 V of the Shelly (header pin 4).
- v2.0 only: the Grove connector J3 takes 3.3 V, GND and the two I²C lines from the header, with a 100 nF decoupling capacitor (C1) next to it.

Both boards: 2 layers, FR-4 1.6 mm, KiCad 10. ERC and DRC report no errors.

## Connection

The adapter header J1 (bottom side) matches the Shelly header pin for pin:

| Pin | v1.0 | v2.0 | Shelly 1 Gen3 | Shelly 1 Gen4 |
|---|---|---|---|---|
| 1 | IN (from the thermostat OpenTherm output) | IN | GPIO6 | GPIO18 |
| 2 | not connected | Grove SDA | GPIO21 (U0TXD) | GPIO16 (U0TXD) |
| 3 | OUT (to the thermostat OpenTherm input) | OUT | GPIO20 (U0RXD) | GPIO17 (U0RXD) |
| 4 | +3.3 V | +3.3 V (also Grove VCC) | +3.3 V | +3.3 V |
| 5 | not connected | not connected | EN | EN |
| 6 | not connected | Grove SCL | GPIO9 (boot) | GPIO9 (boot) |
| 7 | GND | GND (also Grove GND) | GND | GND |

These are the default pins of the two YAML files (`opentherm_out_pin`, `opentherm_in_pin`, `i2c_sda_pin`, `i2c_scl_pin`), so no change is needed. J2 takes the two OpenTherm wires from the boiler, in either order.

## Grove connector (v2.0)

J3 is a standard Grove (HY2.0) socket: the cable of the M5Stack modules plugs in directly.

| J3 pin | Signal | Grove cable |
|---|---|---|
| 1 | GND | black |
| 2 | +3.3 V | red |
| 3 | SDA | yellow |
| 4 | SCL | white |

- **ENV III**: supported by the firmware with no changes. Once the sensor delivers data, *ENV III (SHT30 + QMP6988)* appears among the options of *Settings → Temperature source*, with its offsets and the sea-level switch. With a remote source selected, it also takes over when the MQTT / Ecowitt data stops arriving, as on the other versions. See [ENV III on the Shelly](../../docs/en/hardware.md#env-iii-on-the-shelly-adapter-v20).
- **Other modules**: only 3.3 V I²C modules, powered by the 3.3 V of the Shelly. Add them to the YAML on the `bus_i2c` bus.
- **Boot pin**: SCL is GPIO9, the boot pin of the Shelly. The pull-ups of the modules keep it high, as a normal start needs; a module that pulled SCL low at power-on would stop the Shelly from starting.
- Without a module connected, the log shows at start-up that no I²C device was found and the SHT3x / QMP6988 are marked as failed: harmless.

## Safety

- **Power the Shelly only from 12 V DC, from an isolated supply (SELV)**, between +12V and L (⊥), as printed on the board. Never connect the mains to a Shelly that has the adapter fitted.
- The header of the Shelly is not isolated from the mains: with AC power it is at mains voltage. On v2.0 this applies to the Grove connector, the cable and the module too: they are safe to touch only because the Shelly is powered at 12 V SELV.
- The optocouplers give functional isolation between the boiler line and the Shelly (about 2.5 mm of clearance on the board), not a barrier designed for mains voltage, and the boiler wires must never be at mains voltage.
- Flash the Shelly with the adapter removed; after the first flash, updates go over the air.

## Bill of materials

v1.0:

| Ref | Value | Part | Package | LCSC |
|---|---|---|---|---|
| D1 | 4.7 V Zener | BZT52C4V7S | SOD-323 | C353517 |
| D2 | 15 V Zener | BZT52C15S | SOD-323 | C353555 |
| D3 | 4.3 V Zener | BZT52C4V3S | SOD-323 | C353519 |
| D4 | bridge rectifier | DF10S | SDIP-4L | C96025 |
| Q1 | PNP transistor | BC858B | SOT-23 | C8584 |
| R1, R4 | 330 Ω | 0805W8F3300T5E | 0805 | C17630 |
| R2 | 220 Ω | 0805W8F2200T5E | 0805 | C17557 |
| R3 | 100 Ω | 0805W8F1000T5E | 0805 | C17408 |
| R5 | 1.5 kΩ | 0805W8F1501T5E | 0805 | C4310 |
| U1, U2 | optocoupler | EL817S1(C)(TU)-F | SOP-4 | C2912100 |
| J1 | 1×7 pin header, 1.27 mm pitch, vertical | — | bottom side | hand-soldered |
| J2 | 2-way screw terminal, 5.08 mm pitch | Metz Connect RT01602HBWC | — | hand-soldered |

v2.0: same parts as v1.0, except:

| Ref | Value | Part | Package | LCSC |
|---|---|---|---|---|
| D4, D5 | dual diode (replaces the DF10S) | BAV99,215 | SOT-23 | C2500 |
| C1 | 100 nF X7R | CC0805KRX7R9BB104 | 0805 | C49678 |
| J3 | Grove socket, 4 pins, 2.0 mm, horizontal SMD | CAX HY2.0-4P-WT | SMD | C722729 |

J1 and J2 are not in the JLCPCB BOM: they are soldered by hand after assembly. J3 on v2.0 is assembled by JLCPCB.

J1 is a standard 1.27 mm male header with 0.4 mm square pins, the size the female socket inside the Shelly is made for: on a new Shelly it holds firmly. It holds loosely, or not at all, on a Shelly whose socket was spread by flashing it with solid wires or needles (see the warning in the [Shelly 1 Gen3 version](../../docs/en/hardware.md#shelly-1-gen3-version)).

## Ordering from JLCPCB

1. Upload `jlcpcb/OpenTherm_Shelly1_gerbers.zip` of the chosen version ([v1.0](v1.0/jlcpcb/), [v2.0](v2.0/jlcpcb/)); it holds the same files as its `gerbers/` folder.
2. PCB: 2 layers, FR-4, 1.6 mm, LeadFree HASL, any colour. At the time of the order, *Economic* assembly required a HASL finish.
3. PCB Assembly: *Economic*, top side. Upload `OpenTherm_Shelly1_BOM_JLCPCB.csv` and `OpenTherm_Shelly1_CPL_JLCPCB.csv` from the same folder.
4. The rotations in the CPL files are already corrected for JLCPCB (v1.0: Q1 at 270°, D4 at 0°; v2.0: Q1, D4 and D5 at 270°, J3 at 0°, C1 at 180°). Check the placement preview anyway: the pin 1 dot of U1 and U2, the orientation of the Zener diodes and of the SOT-23 parts, and on v2.0 the Grove connector with its opening towards the board edge.

Options and prices change; check them on the order page.

## Files

Each version folder ([`v1.0/`](v1.0/), [`v2.0/`](v2.0/)) contains:

| Folder | Contents |
|---|---|
| `kicad/` | KiCad project (`.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) and the ERC and DRC reports |
| `gerbers/` | Gerber and drill files, as exported by KiCad |
| `jlcpcb/` | Gerber zip, BOM and CPL for JLCPCB |
| `docs/` | schematic PDF and renders of the board; v1.0 also photos of the assembled board |

The boards refer to vendor 3D models as `${KIPRJMOD}/3dmodels/…`: TE Connectivity 282837-2 for the terminal block, Sharp PC817X2NIP0F for the optocouplers, and on v2.0 the HY2.0-4P model of LCSC part C722729 (`CONN-SMD_HY2.00-WS-4P.wrl`). They are not included: to see them in the 3D viewer, download them from the vendors' sites (or from the LCSC / EasyEDA page of the part) into `kicad/3dmodels/`.

## License

The KiCad files, Gerbers and documents in this folder are released under the [MIT](../../LICENSE) license, like the rest of the project. The OpenTherm circuit is the work of [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter).
