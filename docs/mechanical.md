# Mechanical design

The arm moves a probe and gripper over a flat bed. It has five servos: four MG995 and one MG90S.

```
            top view                                     side view (turret)
                                                          ┌──── gripper beam ────┐
        tip pin ●                                         │  C-jaw         C-jaw │
              ╱ ╲   distal links (89)                     └──┬──────┬─────────┬──┘
             ╱   ╲                                           │ turret│  Z rack ┃
   crank 89 ●     ● crank 89                                 │ (yaw) │         ┃
             ╲   ╱                                        ───┴───────┴──     ▼ IR probe
         L ●───────● R   servo shafts, 25 mm apart
```

## How it works

### 1. Five-bar crank linkage (X/Y)

- Two **MG995** servos sit side by side, with their shafts **25 mm** apart.
- Each drives an **89 mm** crank, and an **89 mm** distal link joins each crank to a shared **tip pin**.
- Turning the two cranks moves the tip anywhere in a kidney-shaped area in front of the base.
- The linkage always works *elbows-out*: the left elbow stays to the left and the right elbow to the right.
- The **carriage** is bolted to the **left distal link**. It turns with that link as the arm moves.
- The turret axis sits **20 mm back from the tip pin**, along the left link.

### 2. Turret (heading)

- An **MG995** on the carriage turns everything above it: the gripper beam, the jaws and the Z rack.
- The firmware counter-rotates the turret as the left link swings, so the gripper's world heading stays fixed while X/Y moves.

### 3. Self-centring gripper

- An **MG995** at the middle of a **274 mm beam** drives a **64 mm bar** (32 mm each side of the shaft).
- Two **48 mm links** connect the bar ends to two sliders on the beam, and each slider carries a C-shaped jaw.
- When the bar turns, both jaws move in or out by the same amount, so the part is always centred on the turret. That makes the gripper a good tool for squaring a sheet.

Jaw opening for a bar angle φ (measured from the beam):

```
opening = 2 · ( 32·cos φ + √(48² − (32·sin φ)²) − 16 )   mm
```

| Bar angle φ | Opening |
|---|---|
| 0° (bar along the beam) | 128 mm (fully open) |
| 90° (bar across the beam) | ≈ 39.6 mm (closed) |

The legs of the beam end about 10 mm above the base floor. Around the gripper servo, the beam has a 23 × 43 mm cut-out.

### 4. Z rack and IR probe

- An **MG90S** drives a **17-tooth pinion** with a pitch radius of about 8.25 mm.
- The pinion moves a vertical rack about **0.144 mm per servo degree**, which gives roughly **±13 mm** of Z travel around mid-stroke.
- The **IR sensor** is mounted at the bottom end of the rack, **33.5 mm from the turret axis**. That point is what the firmware calls the *probe*.

## Home pose

With **all five servos at 90°**, the arm sits in the home pose, which is the origin of the work coordinates:

| Joint | Home position |
|---|---|
| Left / right crank | Splayed 45° outwards (left crank at 135°, right at 45°, measured from +X) |
| Turret | Gripper beam in its CAD orientation (heading 0°) |
| Gripper | Bar along the beam: jaws fully open |
| Z rack | Mid-travel (Z = 0) |
| Probe | 125.23 mm ahead of the crank shafts, 4.62 mm to the side: work position (0, 0, 0) |

The servos are limp at boot. Put the arm in this pose by hand before powering them on.

## Work coordinates

| Axis | Direction |
|---|---|
| +X | To the right, seen from behind the base servos |
| +Y | Forward, away from the base servos |
| +Z | Up |
| Heading | Gripper/turret direction in the world: 0° at home, positive anticlockwise |

## Motion limits

The firmware rejects any target, and any point along a path, that would break one of these rules:

| Limit | Value | Reason |
|---|---|---|
| Left crank angle (from +X) | ≥ 62° | Otherwise the left crank hits the right servo's hub |
| Right crank angle (from +X) | ≤ 118° | Otherwise the right crank hits the left servo's hub |
| Left − right crank angle | ≥ 10° | Stops the cranks from crossing |
| Angle between the distal links | 20°–160° | Keeps the links from folding flat or straightening into a singular position |
| Elbows-out | Required | Stops the linkage from flipping into the other configuration |
| Per-servo soft limits | Set in calibration | Mechanical end stops of each joint |

All these values can be changed at run time with `GEO` (see [Firmware → Geometry](firmware.md#geometry-geo)).

## Fabrication

| File | Process | Notes |
|---|---|---|
| `3D MODEL/cranker.step` | Full assembly | Use it for measurements and fit checks |
| `3D MODEL/Laser cutted parts.dxf` | Laser-cut acrylic | Units: mm. 39 outlines and 60 holes nested on a ≈ 340 × 293 mm sheet |
| `3D MODEL/3D printed parts.stl` | FDM printing | All printed parts in one file, ≈ 146 × 159 × 45 mm |

### Assembly tips

1. **Centre each servo before fitting its horn.** Send `S n 90` with the servos powered, or use the raw-pulse field on the control page.
2. **Fit the two cranks at 45° outwards**, at 135° and 45° from +X.
3. **Fit the turret** so the beam matches the CAD orientation.
4. **Fit the gripper bar along the beam**, with the jaws fully open.
5. **Fit the pinion with the rack at mid-travel.**
6. **Check every joint by hand** before powering on. The links should move freely with no binding at the pins.
