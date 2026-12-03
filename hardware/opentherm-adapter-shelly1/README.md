# OpenTherm adapter for Shelly 1 Gen3 / Gen4

A small board that connects a Shelly 1 Gen3 or Gen4 running CoperniTherm ([`thermostat-shelly1g3.yaml`](../../thermostat-shelly1g3.yaml), [`thermostat-shelly1g4.yaml`](../../thermostat-shelly1g4.yaml)) to the two-wire OpenTherm line of a boiler. It plugs into the 7-pin header on the back of the Shelly and has a screw terminal for the two OpenTherm wires.

**Status: version 1.0, not yet tested.** The design passes ERC and DRC with no errors; 20 assembled boards were ordered from JLCPCB in December 2026. Until a board has worked on a real boiler, treat it as a prototype. Reports, good or bad, are welcome: see [Contributing](../../README.md#contributing).

<p><img src="docs/board_top.png" width="480" alt="Top side render"> <img src="docs/board_bottom.png" width="480" alt="Bottom side render"></p>

## Circuit

The circuit is the *OpenTherm Adapter* by [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), redrawn in KiCad with SMD parts; the schematic is in [`docs/OpenTherm_Shelly1_schematic.pdf`](docs/OpenTherm_Shelly1_schematic.pdf).

- Two optocouplers (EL817, equivalent to the PC817) separate the boiler line from the Shelly: one carries the requests of the thermostat to the line, the other brings the answers of the boiler back.
- The bridge rectifier D4 makes the OpenTherm pair polarity-free, as the OpenTherm specification requires.
- The boiler side is powered by the OpenTherm line itself; the Shelly side by the 3.3 V of the Shelly (header pin 4).

Board: 34 × 28.5 mm, 2 layers, FR-4 1.6 mm, KiCad 10.

## Connection

The adapter header J1 (bottom side) matches the Shelly header pin for pin:

| Pin | Adapter | Shelly 1 Gen3 | Shelly 1 Gen4 |
|---|---|---|---|
| 1 | IN (from the thermostat OpenTherm output) | GPIO6 | GPIO18 |
| 2 | not connected | GPIO21 (U0TXD) | GPIO16 (U0TXD) |
| 3 | OUT (to the thermostat OpenTherm input) | GPIO20 (U0RXD) | GPIO17 (U0RXD) |
| 4 | +3.3 V | +3.3 V | +3.3 V |
| 5 | not connected | EN | EN |
| 6 | not connected | GPIO9 (boot) | GPIO9 (boot) |
| 7 | GND | GND | GND |

These are the default pins of the two YAML files (`opentherm_out_pin`, `opentherm_in_pin`), so no change is needed. J2 takes the two OpenTherm wires from the boiler, in either order.

## Safety

- **Power the Shelly only from 12 V DC, from an isolated supply (SELV)**, between +12V and L (⊥), as printed on the board. Never connect the mains to a Shelly that has the adapter fitted.
- The header of the Shelly is not isolated from the mains: with AC power it is at mains voltage. The optocouplers give functional isolation between the boiler line and the Shelly (about 2.5 mm of clearance on the board), not a barrier designed for mains voltage, and the boiler wires must never be at mains voltage.
- Flash the Shelly with the adapter removed; after the first flash, updates go over the air.

## Bill of materials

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

J1 and J2 are not in the JLCPCB BOM: they are soldered by hand after assembly.

## Ordering from JLCPCB

1. Upload [`jlcpcb/OpenTherm_Shelly1_gerbers.zip`](jlcpcb/OpenTherm_Shelly1_gerbers.zip) (the same files as in [`gerbers/`](gerbers/)).
2. PCB: 2 layers, FR-4, 1.6 mm, LeadFree HASL, any colour. At the time of the order, *Economic* assembly required a HASL finish.
3. PCB Assembly: *Economic*, top side. Upload [`OpenTherm_Shelly1_BOM_JLCPCB.csv`](jlcpcb/OpenTherm_Shelly1_BOM_JLCPCB.csv) and [`OpenTherm_Shelly1_CPL_JLCPCB.csv`](jlcpcb/OpenTherm_Shelly1_CPL_JLCPCB.csv).
4. The rotations in the CPL file are already corrected for JLCPCB (Q1 at 270°, D4 at 0°). Check the placement preview anyway: the pin 1 dot of U1, U2 and D4 and the orientation of the Zener diodes.

Options and prices change; check them on the order page.

## Files

| Folder | Contents |
|---|---|
| [`kicad/`](kicad/) | KiCad project (`.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) and the ERC and DRC reports |
| [`gerbers/`](gerbers/) | Gerber and drill files, as exported by KiCad |
| [`jlcpcb/`](jlcpcb/) | Gerber zip, BOM and CPL for JLCPCB |
| [`docs/`](docs/) | schematic PDF and renders of the board |

The board refers to two vendor 3D models (TE Connectivity 282837-2 for the terminal block, Sharp PC817X2NIP0F for the optocouplers) as `${KIPRJMOD}/3dmodels/…`. They are not included: to see them in the 3D viewer, download them from the vendors' sites into `kicad/3dmodels/`.

## License

The KiCad files, Gerbers and documents in this folder are released under the [MIT](../../LICENSE) license, like the rest of the project. The circuit is the work of [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter).
