# Boiler compatibility

[← CoperniTherm](../../README.md) · **English** · [Italiano](../it/boilers.md)

OpenTherm is a standard, but boilers do not all read it the same way. The **OTGateway** project ([github.com/Laxilef/OTGateway](https://github.com/Laxilef/OTGateway)), an OpenTherm gateway used with many boilers for years, has collected what its users found and keeps a [list of boilers](https://github.com/Laxilef/OTGateway/wiki/Boilers) with the settings each one needed. CoperniTherm learnt from it in two ways: some measures are always active in the firmware, and the compatibility options have **the same names and meanings as in OTGateway**, so that a setting reported there can be copied here. The code is written from scratch: OTGateway is released under GPL-3.0, CoperniTherm under MIT, and no line of OTGateway is used.

## Measures always active

| Problem | What the firmware does |
|---|---|
| A boiler that never answers a message (instead of replying *Unknown-DataId*) would stop all the others: ESPHome's OpenTherm component sends the same message again until it gets an answer, so status and flow setpoint would no longer reach the boiler | after two attempts without an answer the thermostat sends a status request in its place, so the cycle goes on; a reading skipped three times running, while the boiler answers the status, is left out for 10 minutes and its field stays empty; status and flow setpoint are never left out; when nothing answers (adapter unplugged, boiler off) nothing is left out, and when the boiler answers again after a silence every reading is asked at once |
| A flow setpoint the boiler rejects, or changes into another value (outside its range) | the answer of the boiler is checked at every message: *OpenTherm notice* says what it accepts instead |
| A maximum flow temperature set on the boiler (or the knob of the boiler) lower than *Flow temperature maximum*: the upper part of the PID range does nothing | the maximum is read (ID 57) and compared: *OpenTherm notice* asks to raise the limit of the boiler or to lower *Flow temperature maximum* |
| A boiler that keeps reporting the last modulation with the flame off, or 0 °C for a sensor it does not have | modulation 0 with the flame off; a flow temperature of 0 °C or less is not shown |
| Problems that show only now and then | link counters (*OpenTherm requests*, *missed answers*, *longest status gap*): useful in a report |
| After a rare internal error ESPHome's OpenTherm component stops for good | if no request has left for 2 minutes and the boiler has answered since the start, the thermostat restarts by itself, so that the boiler is driven again; with nothing connected a restart would not help, so it only writes a warning in the log |

On some boilers **the heating temperature knob of the boiler is a hard limit** (reported for the Ideal Logic Heat2): set it at least to *Flow temperature maximum*, otherwise the boiler stops there whatever the thermostat asks.

## Compatibility options

*Settings → OpenTherm boiler → Boiler compatibility (OTGateway options)*, shown with the OpenTherm output; the names are those of OTGateway. All are off by default: the requests are then those of the OpenTherm specification.

| Option (as in OTGateway) | What it changes | MQTT `set` key |
|---|---|---|
| *Circuit disabling action* | what the boiler receives when the heating stops: *Disable circuit and set the target temperature to 0* (default), *Set the target temperature to 0* (heating left enabled, the burner stops on the setpoint: for boilers that stop the pump at once when the heating is disabled; if the boiler refuses the 0 the heating is disabled anyway and *OpenTherm notice* says so), *Disable circuit only* (the last flow setpoint stays) | `ot_disabling_action`: `disable_and_zero` / `zero_setpoint` / `disable` |
| *Fix for Immergas boilers* | 0xCA in the low byte of the status request | `ot_immergas_fix` |
| *Summer/winter mode* | summer/winter flag of the status request (bit 5) on | `ot_summer_winter_mode` |
| *Heating state as summer/winter mode* | the flag follows the heating: on while the heating is off (with *Summer/winter mode* also on: on while heating) | `ot_heating_state_as_summer_winter` |
| *DHW blocking* | hot water blocking flag of the status request (bit 6) on | `ot_dhw_blocking` |
| *CH2 always enabled* | second heating circuit always enabled (bit 4) | `ot_ch2_always_enabled` |
| *Duplicate heating to CH2* | the second circuit gets the same heat request and flow setpoint (ID 8) | `ot_duplicate_heating_to_ch2` |
| *Sync max heating temp with target temp* | the maximum flow temperature of the boiler (ID 57) is written equal to the flow setpoint; the boiler may keep it in its memory, so use it only if the boiler needs it | `ot_sync_max_temp` |
| *Master member ID* | MemberID code sent to the boiler (ID 2); 0 = not sent | `ot_member_id` (0–255) |
| *Master flags* | flags sent with the Master member ID; 0 = those reported by the boiler | `ot_master_flags` (0–255) |
| *Max modulation level* | highest burner power the boiler may use, in % (ID 14); 0 = not sent, the boiler keeps its own | `ot_max_modulation` (0–100) |

## Before changing anything

The settings of the list below were found by OTGateway users, some of them years ago, on boilers with a given control board and firmware: the manufacturer may have changed both since, and the same model may now work with the standard requests. So:

1. start with **all the options off** (the default) and check that the boiler heats, stops and modulates;
2. change something **only if the boiler shows a problem**, and only the setting given for your model;
3. one setting at a time, checking *OpenTherm status*, *OpenTherm notice* and the link counters after each change;
4. if the change does not help, put it back: a setting that is not needed can make another boiler work worse.

| What the boiler does | What to try (only if it happens) |
|---|---|
| It answers (status *Connected*) but does not heat, although *Flow setpoint* is above 0 | the settings of your model in the list; without one: *Summer/winter mode*, or *Heating state as summer/winter mode*; then *CH2 always enabled* or *Duplicate heating to CH2* |
| Immergas boiler that does not answer or ignores the requests | *Fix for Immergas boilers* |
| When the heating stops, the pump stops at once (no pump overrun) | *Circuit disabling action* = *Set the target temperature to 0* |
| The boiler is in the list with a member ID | *Master member ID* with that number |
| Hot water problems on a boiler of the list that mentions *DHW blocking* | *DHW blocking* as given for the model |
| *OpenTherm notice*: the boiler accepts another flow setpoint | set *Flow temperature minimum* / *maximum* within the range of the boiler |
| *OpenTherm notice*: boiler maximum below *Flow temperature maximum* | raise the maximum on the boiler (panel or knob), or lower *Flow temperature maximum*; *Sync max heating temp with target temp* only if the boiler cannot be set otherwise |
| *OpenTherm notice*: no answer to a Data-ID | nothing to do: that reading stays empty; a report is welcome |

## Boilers reported by OTGateway users

From the [OTGateway list](https://github.com/Laxilef/OTGateway/wiki/Boilers) (December 2026), translated into the settings of CoperniTherm. These are reports of OTGateway users, **not tests of CoperniTherm**, and the settings apply **only if your boiler shows the problem** (see above). "Not reported" lists the readings that the boiler did not provide: their fields stay empty, nothing to set.

| Make | Model | Set in CoperniTherm, only if needed | Notes |
|---|---|---|---|
| Baxi | LUNA Duo-tec E 24 | *CH2 always enabled* (only with boiler parameter P67 = 02), *Heating state as summer/winter mode* | |
| Baxi | Luna Duo-Tec 1.24 | *CH2 always enabled* (with boiler parameters P67 = 0 and P10 = 0) | |
| Baxi | AMPERA, AMPERA Pro | *Master member ID* = 4 | OTGateway also needs *Ignore diag state*: not needed here (CoperniTherm does not use the diagnostic flag). Not reported: pressure, exhaust and return temperature |
| Baxi | Slim 1.620 IN | Bertelli board: *Heating state as summer/winter mode*. Any board without an indirect hot water cylinder: *DHW blocking* (with a cylinder it stays off) | Siemens board: no option. Pressure and DHW flow not reported. Reported problem: on some Bertelli boards (2023–2024) the boiler hangs when its weekly anti-legionella cycle starts |
| Baxi | LUNA-3 COMFORT | none available | OTGateway users enable *Duplicate DHW to CH2*, which concerns the hot water temperature: CoperniTherm leaves the hot water to the boiler |
| Baxi | ECO Four 24 F | none | modulation only during hot water; pressure and DHW flow not reported |
| Baxi | ECO-4s | none; leave *Max modulation level* at 0 | ID 14 not supported; DHW flow not reported |
| Beretta | MyNute X 20 R.S.I., MyNute X 30 R.S.I. | none: *Summer/winter mode* must stay off | fan speed, DHW flow, exhaust CO2 not reported |
| De Dietrich | PMC-M 24/28MI PLUS | *Master member ID* = 11, *Summer/winter mode*; *CH2 always enabled* off | pressure, DHW flow, exhaust temperature not reported |
| De Dietrich | MS 24 FF | none | the diagnostic flag is always on (no effect here); fault code not reported |
| Ferroli | DOMIcompact C 24 (board MF08FA) | *Master member ID* = 211 | pressure not reported |
| Ferroli | Divatech D C24 | *Summer/winter mode* | modulation not reported |
| Ideal | Logic Heat2 H18 | none | the temperature control of the boiler is a hard limit: set it at least to *Flow temperature maximum* |
| Ideal | Logic C30 | none; leave *Max modulation level* at 0 | ID 14, exhaust temperature and pressure not supported |
| Immergas | Nike Mythos 24, Victrix Zeus 25 | *Fix for Immergas boilers* | Victrix Zeus: DHW flow not reported |
| Immergas | Eolo Mythos 24 4 R | *Fix for Immergas boilers*, *CH2 always enabled* | |
| Intergas | Xtreme 36 | *Master member ID* = 173 | |
| Italtherm | Time Max 30F | *Summer/winter mode* | pressure not reported |
| ATAG | E325EC | *Master member ID* = 48, *Summer/winter mode* | |
| Viessmann | Vitodens 100-W B1KC150 | *Summer/winter mode*, *Duplicate heating to CH2* | |
| Viessmann | Vitodens 100-W B1HC042 | none available | OTGateway users enable *Duplicate DHW to CH2* (hot water temperature, left to the boiler here) |
| Warmhaus | Enerwa Plus | *Heating state as summer/winter mode* | |
| Rinnai | M060SN | none | OTGateway users switch off *Get min/max temp from boiler*: CoperniTherm does not read those limits |
| Termet | Gold Plus 2 | none | reported problem: hot water cannot be switched off (CoperniTherm never switches it off) |

Reported as working **with the default settings of OTGateway**: Baxi ECO Nova, NUVOLA Duo-tec HT 16, LUNA-3, Duo-tec Compact 24, ECO Life 1.24 F, Eco 5 Compact; Beretta MySmart 20 R.S.I.; Ferroli Kalis 24C, Atlas D Unit 30, Bluehelix Hitech RRT 28C / 24C, Fortuna F24, Bluehelix 25K50; Ideal Vogue Max 32; Intergas Kombi Kompakt; Remeha Calenta Ace 40C, Avanta Plus 28C; Viessmann Vitodens 0-50w; AEG GBA124; Termet Ecocondens Silver 35kW, RED by Termet; Radiant R2KA; Baltur Tesis 24; Navien NCB700; Buderus Logamax U072; Bosch GAZ 6000 W; Mizudo M24TH / M15TH; Vaillant hrSOLIDE VHR NL 18-22C; Nova Florida Delfis CTFS 24; Hoval Topgas Combi; EVAN EXPERT PLUS. Several do not report some readings (pressure, return or exhaust temperature, DHW flow): those fields stay empty.

## Differences from the defaults of OTGateway

The defaults of CoperniTherm follow the OpenTherm specification; those of OTGateway, with which the boilers above were tested, differ in five points. If a boiler reported as working "with the defaults" does not work here, set these like OTGateway, one at a time:

| Setting | CoperniTherm | OTGateway |
|---|---|---|
| *CH2 always enabled* | off | on |
| *Max modulation level* | not sent (0) | 100 %, always sent |
| *Sync max heating temp with target temp* | off | on |
| *Master member ID* 0 | ID 2 not sent | the code of the boiler sent back: enter the value shown in *Boiler member ID* |
| *Get min/max temp from boiler* | not available: the maximum (ID 57) is only read and compared (*OpenTherm notice*) | the limits of the boiler adapt the flow temperature range |

Options of OTGateway not available in CoperniTherm, because the thermostat drives only the heating and leaves the hot water to the boiler: *Duplicate DHW to CH2*, *DHW state as DHW blocking* (no effect with the hot water always enabled), *Ignore diag state* (the diagnostic flag is not used), native OTC mode, date and time on the boiler, fault reset from the thermostat.
