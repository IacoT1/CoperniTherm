# Table base for the Ecowitt WN31

A stand for the Ecowitt WN31 (WH31) room sensor: no hooks on the wall, and the sensor goes with you from the living room to the bedroom.

![The WN31 on its base](docs/render.png)

**Fuoco** (Italian for *focus*) is a low elliptical pebble. The sensor stands on the long axis, towards one focus, leaning back 8° so the display reads from a sofa or a bed; the other half stays free. The emblem repeats the idea: an ellipse with a dot at its focus, wired to the name by a circuit trace, in a typeface drawn for this part.

| | |
|---|---|
| Size | 120 × 80 × 19 mm |
| Sensor | Ecowitt WN31 / WH31, 42 × 18 mm, curved faces |
| Fit | pocket shaped on the curved section of the sensor, 0.3 mm clearance, four ribs that hold it; the sensor lifts straight out to change the batteries |
| Relief | 1 mm high, traces 0.95 mm wide |
| Printing | flat on the bed, no supports |

## Files

| File | |
|---|---|
| [`base-fuoco-wn31.step`](base-fuoco-wn31.step) | the solid, for CAD |
| [`base-fuoco-wn31.stl`](base-fuoco-wn31.stl) | one color, for a printer or a printing service |
| [`base-fuoco-wn31-2colors.3mf`](base-fuoco-wn31-2colors.3mf) | two colors, body and relief, for multi-material printers (Bambu Studio, OrcaSlicer) |
| [`base-fuoco-wn31-2colors-body.stl`](base-fuoco-wn31-2colors-body.stl), [`base-fuoco-wn31-2colors-relief.stl`](base-fuoco-wn31-2colors-relief.stl) | the same two parts as separate STL files, already aligned |

## Printing

- For an online printing service, upload the STL: some converters misread the curved surfaces of a STEP.
- The relief follows the dome, so a filament change at one layer height does not separate it from the body: for two colors use a multi-material printer, or paint the relief.

## License

Copyright (C) 2026 IacoT1. Released under the [CERN-OHL-S v2](LICENSE). Source location: https://github.com/IacoT1/CoperniTherm/tree/main/hardware/sensor-base-wn31. Ecowitt is a trademark of its owner; this part is not affiliated with it.
