# Crank Arm Aligner

![Crank Arm Aligner prototype: five-bar crank linkage on two MG995 servos, with the turret, gripper beam and C-jaws](images/arm-prototype.webp)

![Fusion 360 assembly in motion: the five-bar cranks, turret and Z rack-and-pinion](images/fusion-assembly.gif)

A crank-based arm and sensing system that finds misaligned sheets (like the ones used in CNC machining and laser cutting) and automatically moves them back into place with a gripper.

The arm is a five-bar crank linkage driven by two servos. A turret on its tip carries a self-centring gripper and a vertical Z rack, with an IR sensor at the bottom of the rack. Everything runs from a **PCBCupid Glyph-C3 (ESP32-C3)** on a custom carrier PCB, and you control it from a browser over Wi-Fi.

Built for **PCBCupid Hardware Hackathon 4.0, Problem Statement 08: Automatic Sheet Alignment, Skew Compensation and Thickness Measurement**.

| | |
|---|---|
| ![PCB 3D view](PCB/3D.png) | ![PCB layout](PCB/PCB%20Design.png) |

## Problem Statement 08

In laser cutting, CNC routing and other sheet-processing machines, the raw sheet is usually placed on the bed by hand. When it is shifted, rotated, uneven, or a different thickness than expected, the parts come out the wrong size, material is wasted and the machine runs with the wrong settings.

The challenge is to build a **camera-independent** sensing system that:

- finds the sheet's boundaries
- measures its angular misalignment (skew)
- determines its thickness
- establishes the actual workpiece origin

It must use physical probing, displacement measurement, proximity sensing or other non-vision methods to calculate coordinate corrections and confirm the material is consistent before processing.

### How this project answers it

| Requirement | Our solution |
|---|---|
| Camera-independent sensing | An IR proximity sensor on the probe measures edges, angle, reflectivity/material and distance. The arm's joint angles give the probe's exact position for every reading. No camera or vision is used |
| Identify sheet boundaries | The probe scans across the bed (`RASTER`). The IR reading steps where the probe crosses from bed to sheet, and each crossing is an edge point in millimetres |
| Measure angular misalignment | A straight line is fitted through the edge points on each side. Its angle against the machine axis is the skew θ |
| Determine material thickness | The Z rack steps the IR probe through known heights over the bed to calibrate reading against distance. The distance to the sheet surface, taken away from the distance to the bed, gives the thickness |
| Establish the workpiece origin | The two fitted edges are intersected to give the sheet's true corner, which becomes the work origin (X₀, Y₀, θ) |
| Calculate coordinate corrections | The offset (ΔX, ΔY, Δθ) between the measured and nominal origin is reported, ready to apply to the machine's coordinates |
| Verify material consistency | The IR reflectivity at a fixed height identifies the material (metal, acrylic, wood/MDF) against a reference table. Reflectivity and thickness sampled at several points show any variation across the sheet |
| Automatic alignment (beyond detection) | The turret turns the self-centring gripper to θ, the gripper takes hold of the sheet, and the arm rotates and slides it back onto the datum |

The full method is in [Sheet alignment and measurement](docs/alignment.md).

## What it does

- **Moves the probe in millimetres.** Inverse kinematics turns an X/Y/Z position, a heading and a gripper width into five servo angles. Every path is checked against the linkage limits before the arm moves.
- **Scans a sheet.** `RASTER` sweeps a grid and prints the IR reading at each point. From these readings it finds the sheet's edges, skew angle and origin, and identifies the material by its reflectivity.
- **Corrects the sheet.** The turret turns the gripper to the sheet's angle, the jaws close on it, and the arm moves it back to the target position.
- **Runs from a browser.** The board serves a page with:
  - a live top view of the arm
  - jog, gripper, Z and heading controls
  - a calibration table
  - a command console

  No app or internet connection is needed.

## Repository layout

| Path | Contents |
|---|---|
| [`PCB/PCB Design/`](PCB/PCB%20Design) | KiCad 10 project `Hackathon_power`: schematic, board and design rules |
| [`PCB/PCB Design/Gerbers/`](PCB/PCB%20Design/Gerbers) | Fabrication files for a 2-layer, 1.6 mm board |
| [`PCB/External Footprints/Glyph c3/`](PCB/External%20Footprints/Glyph%20c3) | Glyph-C3 symbol and footprint library |
| [`PCB/*.png`](PCB) | Schematic, layout and 3D renders |
| [`3D MODEL/cranker.step`](3D%20MODEL) | Full assembly (STEP) |
| [`3D MODEL/3D printed parts.stl`](3D%20MODEL) | 3D-printed parts |
| [`3D MODEL/Laser cutted parts.dxf`](3D%20MODEL) | Laser-cut acrylic profiles, in mm |
| [`firmware/GlyphC3_ArmIK/`](firmware/GlyphC3_ArmIK) | Arduino sketch: inverse kinematics, motion, Wi-Fi control page and calibration |
| [`docs/`](docs) | Detailed documentation |

## Documentation

1. [Hardware and PCB](docs/hardware.md): the carrier board, pinout, power, bill of materials and ordering the board
2. [Mechanical design](docs/mechanical.md): how the linkage works, dimensions, fabrication and assembly
3. [Firmware and control](docs/firmware.md): building, Wi-Fi, the control page, the command reference, calibration and kinematics
4. [Sheet alignment and measurement](docs/alignment.md): edge detection, skew, origin, thickness, material identification and correction (Problem Statement 08)

## Quick start

1. **Build the board.** Order it from the Gerbers. Solder J1, the four bulk capacitors, R2–R6, R7 and the Glyph-C3. See [Hardware](docs/hardware.md).
2. **Wire it up.**
   - Servos to S1–S5.
   - IR module to IR1 (digital) and IR2 (analogue).
   - Limit switch to LM.
   - Servo battery to the VIN (+) and VOUT (−) pads.
3. **Flash the firmware.**
   - In the Arduino IDE, install the esp32 core.
   - Select the **ESP32C3 Dev Module** board and set **USB CDC On Boot** to **Enabled**.
   - Open `firmware/GlyphC3_ArmIK/GlyphC3_ArmIK.ino` and upload it.

   No extra libraries are needed.
4. **Connect.** Join the `GlyphC3-Arm` Wi-Fi network (password `glyphc3-1234`) and open `http://192.168.4.1`. To have the board join your own network instead, see [Wi-Fi](docs/firmware.md#wi-fi).
5. **Power on safely.** The servos are limp at boot. Put the arm in its [home pose](docs/mechanical.md#home-pose) by hand, then press **Power on**: the servos come up one at a time. See [Safe power-up](docs/firmware.md#safe-power-up).
6. **Calibrate** each servo from the page, then press **Save to board**. See [Calibration](docs/firmware.md#calibration).

## System overview

| Subsystem | Implementation |
|---|---|
| Controller | PCBCupid Glyph-C3 (ESP32-C3) on a custom 2-layer carrier PCB |
| X/Y motion | Five-bar crank linkage, 2 × MG995 |
| Heading | Turret, MG995 |
| Gripping | Self-centring C-jaw gripper, MG995, 40–128 mm |
| Z / probe | Rack and pinion, MG90S, IR sensor at the tip |
| Sensing | LM393 IR module (digital + analogue), limit switch |
| Control | Wi-Fi web page, HTTP API and USB serial commands |
| Fabrication | Laser-cut acrylic and 3D-printed PLA |

## License

[MIT](LICENSE)
