# Hardware and PCB

The carrier board (KiCad project `Hackathon_power`) holds the PCBCupid Glyph-C3 module. It routes five servo signals, the IR sensor and the limit switch to one 18-pin header, and spreads the servo battery supply over wide copper pours with bulk capacitors.

![Schematic](../PCB/Schematic.png)

## Board summary

| | |
|---|---|
| Size | 112.05 × 87.8 mm |
| Layers | 2 (F.Cu / B.Cu), FR4, 1.6 mm, 35 µm copper |
| Mounting | 6 × M4 holes (4.3 mm) |
| Signal tracks | 0.3 mm (servo, IR analogue, limit switch), 0.25 mm (IR digital) |
| Logic power tracks | 0.5 mm (5V, 3V3) |
| Servo power | VBAT and GND copper pours on both layers, stitched with vias |
| Design rules | Fab-specific rule: via-to-track clearance ≥ 0.305 mm (LionCircuits) |
| Source | `PCB/PCB Design/Hackathon_power.kicad_pro` (KiCad 10) |

## Glyph-C3 pin usage

| Glyph-C3 pin | GPIO | Net | Use |
|---|---|---|---|
| 11 | IO10 | `Servo5_cntrl` | Servo header **S1** |
| 12 | IO6 | `Servo4_cntrl` | Servo header **S2** |
| 13 | IO7 | `Servo3_cntrl` | Servo header **S3** |
| 14 | IO20 | `Servo2_cntrl` | Servo header **S4** |
| 15 | IO21 | `Servo1_cntrl` | Servo header **S5** |
| 28 | IO5 | `IR_Sensor` | IR module digital output (IR1) |
| 8 | IO3 | `IR_Sensor_analogue` | IR module analogue output (IR2), ADC1 |
| 27 | IO4 | `Limit switch` | Limit switch (LM), active low |
| 19 | 5V | `5V` | Module 5 V, brought out on J1 |
| 2, 3 | 3V3 | `3v3` | 3.3 V for the IR module |
| 4, 16 | GND | `GND` | Ground |

The firmware addresses the servos by their silkscreen labels: S1 = IO10, S2 = IO6, S3 = IO7, S4 = IO20, S5 = IO21.

Pin choices:

- **Strapping pins** IO2, IO8 and IO9 are kept free, so the board never affects how the chip boots.
- **IO20 and IO21** are the ESP32-C3's UART0 pins, and here they drive servos S4 and S5. The firmware uses the native USB serial instead (**USB CDC On Boot: Enabled**), which keeps both pins free for PWM.

## J1: 18-pin connector

J1 is a single-row 2.54 mm header. Pin 1 is at the bottom of the board, next to the GND labels.

| J1 pin | Silkscreen | Net | Connect to |
|---|---|---|---|
| 18 | — | VBAT | Servo + (power) |
| 17 | — | VBAT | Servo + (power) |
| 16 | — | VBAT | Servo + (power) |
| 15 | — | POWER4 (VBAT through R7) | Servo + (power) |
| 14 | — | POWER4 (VBAT through R7) | Servo + (power) |
| 13 | 3V3 | 3v3 | IR module VCC |
| 12 | 5V | 5V | 5 V in/out of the Glyph-C3 |
| 11 | GND | GND | IR module GND |
| 10 | IR1 | IR_Sensor (IO5) | IR module DO |
| 9 | IR2 | IR_Sensor_analogue (IO3) | IR module AO |
| 8 | S1 | Servo5_cntrl (IO10) | Servo 1 signal: left crank |
| 7 | S2 | Servo4_cntrl (IO6) | Servo 2 signal: right crank |
| 6 | S3 | Servo3_cntrl (IO7) | Servo 3 signal: turret yaw |
| 5 | S4 | Servo2_cntrl (IO20) | Servo 4 signal: Z rack (MG90S) |
| 4 | S5 | Servo1_cntrl (IO21) | Servo 5 signal: gripper |
| 3 | LM | Limit switch (IO4) | Limit switch (other side to GND) |
| 2 | GND | GND | Servo − / switch GND |
| 1 | GND | GND | Servo − / switch GND |

The servo roles above are the firmware defaults. To use a different wiring, reassign them in the [calibration table](firmware.md#calibration) rather than rewiring.

## Power

```
 6 V servo supply + ──► VIN pad ──► VBAT pour ──┬── C1, C2, C3, C7 (bulk) ──► GND
                                                ├── J1 pins 16–18 (servo +)
                                                └── R7 (0 Ω, 1210) ──► J1 pins 14–15 (servo +)
 6 V servo supply − ──► VOUT pad ──► GND pour (shared with the Glyph-C3)

 Glyph-C3 ◄── USB-C, or 5 V on J1 pin 12
```

- **VIN** (+) and **VOUT** (−) are exposed copper pads for soldering the supply leads directly to the power pours.
- **VBAT is a regulated 6 V servo rail**, within the rating of both the MG995 and the MG90S. It is kept separate from the Glyph-C3's logic supply.
- **The Glyph-C3 is powered from its USB-C port** or from 5 V on J1 pin 12. Its ground is common with the servo rail, so the PWM signals share one reference.
- **R7** is a 0 Ω link (1210 footprint) that feeds J1 pins 14–15. It can be replaced with a fuse to protect those outputs.
- **Bulk capacitors.** C1, C2, C3 and C7 (4 × 220 µF) sit across VBAT and GND to absorb the servos' start-up current spikes.

### Signal pull-downs

R2–R6 pull each servo signal line to GND. That holds the lines low while the ESP32-C3 boots, so the servos don't twitch at power-on.

| Resistor | Net | Header |
|---|---|---|
| R2 | Servo1_cntrl | S5 |
| R3 | Servo2_cntrl | S4 |
| R4 | Servo3_cntrl | S3 |
| R5 | Servo4_cntrl | S2 |
| R6 | Servo5_cntrl | S1 |

### Sensor notes

- **IR digital output (IO5):** read with the internal pull-up. LOW means the module's comparator has triggered.
- **IR analogue output (IO3):** read in millivolts. The ESP32-C3 ADC is accurate up to about 2.5 V, so power the module from **3V3** (pin 13) to keep its output in range.
- **Limit switch (IO4):** read with the internal pull-up. Wire it between LM and GND; closing it reads as **ACTIVE**.

## Bill of materials


| Ref | Qty | Part | Footprint | Value |
|---|---|---|---|---|
| U1 | 1 | PCBCupid Glyph-C3 (ESP32-C3) | `Hackathon:GD001-Glyph-C3` | — |
| J1 | 1 | 1×18 pin header, 2.54 mm | `PinHeader_1x18_P2.54mm_Vertical` | — |
| C1, C2, C3, C7 | 4 | Electrolytic capacitor, 10 mm dia × 16 mm, 5 mm pitch | `C_Radial_D10.0mm_H16.0mm_P5.00mm` | 220 µF |
| R2–R6 | 5 | Axial resistor, 1/4 W | `R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm` | 10 kΩ |
| R7 | 1 | SMD resistor, 1210 | `R_1210_3225Metric` | 0 Ω |
| H1–H6 | 6 | M4 mounting hole | `MountingHole_4.3mm_M4` | — |
| — | 4 | MG995 servo | — | left crank, right crank, turret, gripper |
| — | 1 | MG90S servo | — | Z rack |
| — | 1 | LM393 IR sensor module (DO + AO) | — | — |
| — | 1 | Limit switch | — | — |

## Ordering the board

The fabrication outputs are generated from KiCad 10 (*File → Fabrication Outputs*): Gerbers plus Excellon drill files. The Gerbers are in `PCB/PCB Design/Gerbers/`:

| File | Layer |
|---|---|
| `Hackathon_power-F_Cu.gbr` / `-B_Cu.gbr` | Copper, top / bottom |
| `Hackathon_power-F_Mask.gbr` / `-B_Mask.gbr` | Solder mask |
| `Hackathon_power-F_Silkscreen.gbr` / `-B_Silkscreen.gbr` | Silkscreen |
| `Hackathon_power-F_Paste.gbr` / `-B_Paste.gbr` | Paste (only R7 is SMD) |
| `Hackathon_power-Edge_Cuts.gbr` | Board outline |
| `Hackathon_power-job.gbrjob` | Job file (stack-up, sizes) |

Zip the Gerbers and drill files together and upload them to the PCB fab. The board was made by LionCircuits.

### Opening the KiCad project

The Glyph-C3 symbol and footprint are included in the repo. To use them:

1. Open the project and go to *Preferences → Manage Footprint Libraries → Project Specific Libraries*.
2. Set the `Hackathon` library to `PCB/External Footprints/Glyph c3/Hackathon.pretty`.
3. Add `GD001-Glyph-C3.kicad_sym` and `Symbols.kicad_sym` from the same folder as symbol libraries.
