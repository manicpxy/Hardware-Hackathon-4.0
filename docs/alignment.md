# Sheet alignment and measurement

This page explains how the arm solves **Problem Statement 08: Automatic Sheet Alignment, Skew Compensation and Thickness Measurement**. It measures the sheet without a camera and then pushes the sheet back onto the datum.

A single IR proximity sensor on the arm's probe does the sensing. Moved by the arm, it measures:

- **edges:** where the reading changes between bed and sheet
- **angular displacement:** a line fitted through the edge points
- **reflectivity:** which identifies the material and checks it is consistent
- **distance:** with the Z rack, which gives the thickness

## Sensing without a camera

| Sensor | What it measures | Where |
|---|---|---|
| IR proximity sensor (LM393 module) | Analogue: reflected-light level in mV, which depends on surface and distance. Digital: a thresholded "surface present" signal | At the bottom of the Z rack (the probe) |
| Z rack and pinion (MG90S) | Probe height, about 0.144 mm per servo degree, ±13 mm | Turret |
| Five-bar linkage and turret (forward kinematics) | Exact X, Y and heading of the probe for every reading | Whole arm |
| Limit switch | Contact / end-of-travel signal | J1 LM input |

Every IR sample is tagged with the probe's X/Y position. The firmware's forward kinematics computes that position from the servo angles, so each reading is a measurement in millimetres in the machine frame.

## Workflow

```
 1. Reference      2. Scan          3. Edges         4. Skew + origin     5. Thickness     6. Correct
 ┌──────────┐     ┌──────────┐     ┌──────────┐     ┌──────────────┐     ┌──────────┐     ┌──────────────┐
 │ bed level │ ──► │ RASTER   │ ──► │ bed/sheet│ ──► │ line fit,    │ ──► │ Z probe  │ ──► │ ΔX ΔY Δθ out │
 │ (IR mV)   │     │ grid     │     │ crossings│     │ corner       │     │ at N pts │     │ grip + move  │
 └──────────┘     └──────────┘     └──────────┘     └──────────────┘     └──────────┘     └──────────────┘
```

### 1. Reference reading

With the probe over a bare part of the bed, read the IR level:

```
HOME
XY <bed x> <bed y>
IR            → bed level  B  (mV)
XY <sheet x> <sheet y>
IR            → sheet level S (mV)
```

The edge threshold is halfway between the two readings: `T = (B + S) / 2`.

### 2. Boundary scan

Scan the region where the sheet's corner should be. Use a fine step near the corner:

```
SPEED 20
RASTER 60 40 2 <cx> <cy>
```

At each grid point the firmware waits `DWELL` ms for the reading to settle, then prints:

```
PT <x> <y> <IR mV> <IR digital>
```

### 3. Edge points

Each pair of neighbouring scan points with one reading above T and the other below is an **edge crossing**. The edge point is placed by linear interpolation between the two samples:

```
x_e = x₁ + (T − m₁) / (m₂ − m₁) · (x₂ − x₁)        (same for y)
```

The crossings found along the scan rows lie on one sheet edge, and those found along the columns lie on the adjacent edge.

### 4. Skew angle and workpiece origin

Fit a straight line through each edge's points (least squares):

```
edge A:  y = a₁ + b₁·x     →  skew θ = atan(b₁)
edge B:  x = a₂ + b₂·y     →  check: perpendicularity error = atan(b₂) + θ
```

- **θ** is the sheet's angular misalignment against the machine X axis.
- The **workpiece origin (X₀, Y₀)** is where the two fitted lines intersect, which is the true corner of the sheet.
- The **perpendicularity error** shows whether the sheet itself is square.

### 5. Thickness measurement

The analogue IR level depends on how far the surface is from the probe. The Z rack provides a built-in height calibration:

1. Over the bare bed, step the probe in Z and log the IR level at each height. This builds the curve *mV ↔ distance*.

   ```
   Z 10
   IR
   DZ -1
   IR
   …            repeat down to Z -10
   ```

2. Over the sheet, at the same Z, read the IR level and convert it to a distance with the curve.
3. Thickness = bed distance − sheet distance.

### 6. Material identification and consistency

The IR sensor also measures **reflectivity**. With the probe held at a fixed height above the surface, the analogue level depends mainly on the material and its finish:

| Surface (examples) | Typical IR response |
|---|---|
| Bare metal (aluminium, steel) | High reflection |
| Clear or light acrylic, light plywood/MDF | Medium |
| Dark acrylic, dark wood, anodised or painted surfaces | Low reflection |

To identify the material:

1. Record the level for each stock material once, at a set height (for example `Z 0`). This gives a small reference table.
2. During alignment, compare the sheet's reading against that table to confirm the expected material is loaded.

The same readings also check the sheet for consistency. Repeat them at several points spread over the sheet, for example the four corners and the centre, using `TEACH` / `GOTO` to store the points:

| Check | Meaning |
|---|---|
| Reflectivity vs. the reference table | Correct material and finish loaded |
| Reflectivity spread across the sheet | Mixed stock, a protective film, or surface contamination |
| Mean thickness | Compared with the expected stock thickness |
| Thickness spread (max − min) | Warping, an uneven surface, or debris under the sheet |

### 7. Coordinate correction and physical alignment

The result of the measurement is the correction between where the sheet **is** and where it **should be**:

```
ΔX = X₀ − X_nominal
ΔY = Y₀ − Y_nominal
Δθ = θ  − θ_nominal
```

There are two ways to use it:

- **Software correction:** apply (ΔX, ΔY, Δθ) as a work-offset and rotation to the cutting or routing job, so the machine cuts on the sheet where it actually lies.
- **Physical correction:** the arm moves the sheet itself:
  1. `HEAD θ` turns the turret so the self-centring gripper lines up with the skewed sheet edge.
  2. `XY` to the grip point, then `GRIP` closes the jaws. They centre themselves on the part.
  3. `HEAD 0` rotates the sheet square, and `XY` slides it by (−ΔX, −ΔY) onto the datum.
  4. `GRIP 128` releases it. A second scan confirms the new position.

Because the turret heading and the probe position are solved together, the gripper keeps its orientation while the arm moves in X/Y.

## Command summary for one alignment cycle

| Step | Commands |
|---|---|
| Reference | `HOME`, `XY`, `IR` |
| Scan | `SPEED 20`, `RASTER w h step cx cy` |
| Thickness | `Z`, `DZ`, `IR` at each check point (`TEACH n` / `GOTO n`) |
| Align | `HEAD θ`, `XY`, `GRIP mm`, `HEAD 0`, `XY`, `GRIP 128` |
| Verify | `RASTER` again over the corner |

You can send all of these from the control page's console, over USB serial, or over HTTP (`/api/cmd?c=...`). A PC script can therefore run the full cycle and do the line fitting.
