# SLAAPS data record 20261110, revision 1

| Field | Value |
| --- | --- |
| `SLA_DATA_REC` | 20261110 |
| `SLA_DATA_REV` | 1 |
| `SLA_DATA_STATE` | 1 (Calibrated) |
| Declared by | Kael Spry, project lead |
| Date | 2026-11-10 |

The project lead signed off the vehicle data as Calibrated on 2026-11-10. The firmware does not check this
record. It only requires a positive record ID and revision with state Calibrated or Qualified before flight
admission (`validateFlightConfiguration`). Calibrated is not Qualified. It is not flight acceptance, and it grants no
flight, session or actuator permission.

## What the record covers

- QGC parameter file `Tools/slaaps/parameters/slaaps_vehicle.params`: the SLAAPS profile values in it on 2026-11-10, with
  the canard centre correction (`SLA_Cn_ZERO`) set on the board.
- Source data: `src/lib/slaaps/Master_Vehicle_Data_Sheet_Slaaps.xlsx`
  (SHA-256 `92fb4791ab291db2b63a294bf027a1150f0285afc8ab8586cf6f7e48d9e78702`).
- Board checks accepted by the lead:
  - Servo bench on the Pixhawk 6X: canard directions, plug order and bench mix (2026-11-05/06).
  - Canard mechanical centring with `SLA_Cn_ZERO` (2026-11-10).
  - Stick mapping and signs verified as configured: `SLA_R/P/Y_INPUT` 0/1/2, `SLA_R/P/Y_SIGN` +1/-1/+1
    (2026-11-10).

## Provenance of the values (unchanged by the sign-off)

Calibrated declares that the lead accepts this data set for the next test stage. It does not turn modeled values into
measured ones.

- **Measured or lead-supplied:**
  - Mass, CG and inertia diagonal.
  - EDF thrust curve at 42 V.
  - Canard and fin geometry, IMU position.
  - Servo travel, rate, lag and delay.
  - Power range.
- **Declared assumptions:**
  - Zero products of inertia, by symmetry.
  - Sea-level air density.
- **Modeled, not measured:**
  - Canard force and moment derivatives, their uncertainties, and the per-axis moment scales.
  - Rate, attitude and stick gains.
  - Timing and allocator values, including the per-mode activation budgets of 2026-11-10.
  - EDF slew limits.
  - The rear-fin force model (specified, not implemented).

Expect retuning from captive tests.

## Not covered by this record

- **`SLA_EDF_BMAX`**, the EDF commissioning ceiling: set to 1 (full command, about 39 N) by the project lead on 2026-11-12,
  after this revision. It goes into revision 2 together with the updated CAD and thrust data.
- **Acceleration-mode data:** the measured schedule, wrench model and companion parameters.
- **Launcher-stage airspeed source:** the pitot.

## Changing the record

Any change to the profile values above needs a new `SLA_DATA_REV`, an entry in this file, and a deliberate disarmed
re-apply (`SLA_CFG_APPLY`).

## Revision 2 (data sheet of 2026-11-12): Calibrated

Declared Calibrated by the project lead, Kael Spry, on 2026-11-12 (`SLA_DATA_REV` 2, `SLA_DATA_STATE` 1). As with
revision 1, this is not Qualified and not flight acceptance. Source data:
`src/lib/slaaps/Master_Vehicle_Data_Sheet_Slaaps.xlsx` (SHA-256
`1de75cc2f9752ebbc371020690c403f9f7cfcd2827e9da86936f2893603bc5fe`).
The sheet was updated on 2026-11-17 without changing any value: the IMU unit label now reads m, the Frames and Sign-off rows
are filled from the lead's statements, and a Revision log tab maps each cell to its firmware parameter. SHA-256 of the
updated sheet: `b895898386769df65f561c3147a6936cce01eff803bf9319b273477d56f61f8b`. Its formula cells hold no cached values
until the file is opened in a spreadsheet program.

| Quantity | Revision 1 | Revision 2 | Parameter |
| --- | --- | --- | --- |
| Mass | 2.1 kg | 2.05 kg | `SLA_MASS` |
| CG from the tail end | 0.2716 m | 0.233 m | `SLA_CG_X` |
| IMU from the tail end | 0.32375 m | 0.268 m (the sheet labels it mm; read as m) | `EKF2_IMU_POS_X` 0.035 |
| Roll inertia | 0.0072 | 0.0027886 kg m^2 (CAD Izz) | `SLA_I_XX` |
| Pitch, yaw inertia | 0.0595 | 0.0337643 / 0.0337507 kg m^2 | `SLA_I_YY` / `SLA_I_ZZ` |
| Products of inertia | 0, assumed | 8.4e-6 / 8.47e-5 / -7.7e-6 kg m^2 | `SLA_I_XY/XZ/YZ` |
| Canard COP forward of CG | 0.2334 m | 0.166 m | modeled derivatives |
| Rear fin COP aft of CG | 0.1516 m | 0.164 m | fin model (not implemented) |
| Vehicle length | 0.636 m | 0.49 m | none |

Recomputed modeled values (same method as revision 1; still modeled, not measured):
- **Canard moment derivatives:** `SLA_Cn_DMP` / `DMY` are 0.06513 N m/rad, with signs as before. `SLA_Cn_DUP` / `DUY` are
  0.03256 (50%). `DMR`, `DFY` and `DFZ` are unchanged.
- **Moment scales:** `SLA_P_M_SCALE` and `SLA_Y_M_SCALE` are 0.0546 N m. `SLA_R_M_SCALE` stays 0.019.
- **Rate loop:** with b = M_SCALE / I, b is 6.81 for roll and 1.62 for pitch and yaw. The crossover is 5 rad/s for roll
  and 4 rad/s for pitch and yaw.

| Axis | `RATE_P` | `RATE_I` | `SP_ACC` |
| --- | --- | --- | --- |
| Roll | 0.734 | 0.734 | 4.77 |
| Pitch, yaw | 2.47 | 1.98 | 1.13 |

`ATT_P` and the stick rates are unchanged. Roll inertia fell by 2.6 times, so roll gains fell by the same factor. The
revision 1 roll gains would be about 2.6 times too aggressive on this vehicle.

Lead decisions recorded with revision 2 (2026-11-12):
- **Centre of mass:** the CAD moments were taken about the centre of mass.
- **Thrust curve:** `SLA_EDF_T0..T4` stay as they are (0 to 39.23 N, linear, 42 V).
- **Canard centring:** `SLA_Cn_ZERO` stay 0 in the parameter file. The canards are trimmed manually on the board after
  the file is loaded.

Notes for revision 2:
- **CAD frame:** mapped by the project lead (2026-11-12). +Z is forward. Viewed from behind, +Y lies between right and
  up (45 deg from right) and +X between left and up (225 deg from down). The sheet's matrix (tensor entries, kg mm^2) is
  rotated into body FRD.
- **`SLA_EDF_BMAX`:** 1, set by the lead on 2026-11-12.
- **Sheet cells:** the sheet's sign-off and frame cells are blank.

## Revision 3 (wind tunnel 18 to 40 m/s): modeled values only, pending the lead's declaration

The QGC parameter file carries `SLA_DATA_REV` 3 with `SLA_DATA_STATE` 0. The measured data is unchanged from revision 2.
The tunnel envelope is 18 m/s (minimum steady level flight) ramping to 40 m/s (project lead, 2026-11-12).

`SLA_AIRSPD` declares the single airflow at which the derivatives apply; the firmware does not rescale them with speed.
Canard authority grows with dynamic pressure (V^2), so this revision models every derivative at the top speed, 40 m/s
(q = 980 Pa, 9.47 times the 13 m/s values). The fixed gains are then at their design crossover at 40 m/s and lower at
every slower speed: stable across the range in the model, but sluggish at 18 m/s. They are not retuned while armed.

| Value | Revision 2 (13 m/s) | Revision 3 (40 m/s) |
| --- | --- | --- |
| `SLA_AIRSPD`, `SLA_Cn_WASH` | 13 | 40 |
| `SLA_Cn_DFY` / `DFZ` | +-0.39233 | +-3.71437 N/rad |
| `SLA_Cn_DMR` | +-0.02219 | +-0.21012 N m/rad |
| `SLA_Cn_DMP` / `DMY` | +-0.06513 | +-0.61658 N m/rad |
| `SLA_Cn_DUR` / `DUP` / `DUY` | 0.0111 / 0.03256 | 0.10506 / 0.30829 (50%) |
| `SLA_R_M_SCALE` / `P` / `Y` | 0.019 / 0.0546 / 0.0546 | 0.176 / 0.5165 / 0.5165 N m |
| `SLA_R_RATE_P` / `RATE_I` / `SP_ACC` | 0.734 / 0.734 / 4.77 | 0.0792 / 0.0792 / 44.2 |
| `SLA_P,Y_RATE_P` / `RATE_I` / `SP_ACC` | 2.47 / 1.98 / 1.13 | 0.261 / 0.209 / 10.7 |

Signs, `ATT_P` and the stick rates are unchanged.

Modeled crossover with these fixed gains:

| Airspeed | 18 m/s | 25 m/s | 32 m/s | 40 m/s |
| --- | --- | --- | --- | --- |
| Roll | 1.0 rad/s | 2.0 | 3.2 | 5.0 |
| Pitch, yaw | 0.8 rad/s | 1.6 | 2.6 | 4.0 |
| Roll moment available (max) | 0.036 N m | 0.069 | 0.113 | 0.176 |

The EDF reaction torque is unmeasured. If it exceeds the roll authority at low speed, roll cannot be held, so keep the
EDF low until it is measured.

## Revision 4 (tunnel profile A, fixed gains modeled at 20 m/s): modeled values only, pending the lead's declaration

Overlay `Tools/slaaps/parameters/slaaps_tunnel_20ms.params`, written 2026-11-19, `SLA_DATA_REV` 4, `SLA_DATA_STATE` 0. The measured
data is unchanged from revision 2. Reason: the 2026-11-19 tunnel logs show the pitot at 10 to 14 m/s (negative sign) while the
revision-3 gains were designed for 40 m/s, which leaves about 11% of the design authority at 13 m/s.

Method as revision 3, at 20 m/s: derivatives (`SLA_Cn_DF*`, `DM*`, `DU*`), `SLA_x_M_SCALE` and `SLA_x_SP_ACC` are the revision-3 values
x 0.25 ((20/40)^2); `SLA_x_RATE_P` and `RATE_I` are x 4. `SLA_AIRSPD` and `SLA_Cn_WASH` are 20; `SLA_SCH_EN` 0.

| Value | Revision 3 (40 m/s) | Revision 4 (20 m/s) |
| --- | --- | --- |
| `SLA_Cn_DMR` | +-0.21012 | +-0.05253 N m/rad |
| `SLA_Cn_DMP` / `DMY` | +-0.61658 | +-0.15415 N m/rad |
| `SLA_R_M_SCALE` / `P` / `Y` | 0.176 / 0.5165 / 0.5165 | 0.044 / 0.12912 / 0.12912 N m |
| `SLA_R_RATE_P` / `RATE_I` / `SP_ACC` | 0.0792 / 0.0792 / 44.2 | 0.3168 / 0.3168 / 11.05 |
| `SLA_P,Y_RATE_P` / `RATE_I` / `SP_ACC` | 0.261 / 0.209 / 10.7 | 1.044 / 0.836 / 2.675 |

Valid only when the true flow at the vehicle is about 20 m/s. It needs the lead's declaration (`SLA_DATA_STATE` 1) before Manual can arm.

## Revision 5 (tunnel profile B, control schedule on): Calibrated

Declared Calibrated by the project lead, Kael Spry, on 2026-11-21 (`SLA_DATA_REV` 5, `SLA_DATA_STATE` 1, `SLA_SCH_EN` 1). As with the earlier
revisions, this is not Qualified and not flight acceptance, and it grants no flight, session or actuator permission.

Source: overlay `Tools/slaaps/parameters/slaaps_tunnel_schedule.params` (low knot lowered from 18 to 16 m/s on 2026-11-21), loaded after
`slaaps_vehicle.params` and `slaaps_canard_trims.params`. It restates the revision-3 (40 m/s) base so it is correct regardless of load order, and
adds the 2x2 table (16 and 40 m/s indicated by EDF 0 and 1) described under revision 3, with the 16 m/s corners at (16/40)^2 = 0.16 of the 40 m/s
derivatives. Entry needs positive, fresh indicated airspeed from 16 to 40 m/s with the EDF at 0, density 0.9 to 1.35 kg/m^3 and 30 to 42 V.

| File | SHA-256 |
| --- | --- |
| `slaaps_vehicle.params` | `d82ee5b185de04653f9ffc1371bdf32f10e9952a207276bb42b4996a3ed8f1b6` |
| `slaaps_canard_trims.params` | `d3ec580718f69c10c866950585c7883665a523c9ea1ec8178eba0ceceb880a77` |
| `slaaps_tunnel_schedule.params` | `69204111ec4fe675bcb9865bde3ee50bec63131f32ff9ba3b99477bfabf5e4f8` |

Provenance: every table value is modeled, not measured. Evidence from the 2026-11-21 tunnel log `00_26_33` (pitot confirmed: 18.4 to 34.4
m/s indicated) suggests the real canard authority may be up to about 3 times the modeled one (a 3.9 Hz pitch mode at k = 3 on the 20 m/s
profile); this is a hypothesis from one point, not a result. Known open items: pitch and yaw clip at the 12 degree limit at the low end of the
table, yaw wanders about 20 degrees, the interpolation overstates authority by up to about 22% near 22 to 25 m/s, and the EDF reaction torque
is unmeasured. Revision 4 (profile A, 20 m/s fixed gains) remains pending the lead's declaration.

## Revision 6 (launch profile C, launcher stage): modeled values only, pending the lead's declaration

Overlay `Tools/slaaps/parameters/slaaps_launch.params`, written 2026-11-21, `SLA_DATA_REV` 6, `SLA_DATA_STATE` 0. The measured data is
unchanged from revision 2. It selects the launcher stage (`SLA_FLT_STAGE` 2, `SLA_LAUNCH_AS_I` 0, `SLA_LAUNCH_AGE` 100) with the control schedule
off, and the same q-scaling method as revision 3 at 25 m/s indicated: derivatives, `SLA_x_M_SCALE` and `SP_ACC` x 0.3906, `RATE_P` and `RATE_I` x 2.56.
`SLA_LAUNCH_AS` is 20 m/s indicated, set by the lead on 2026-11-21 (basis not recorded here; model check: damping about 0.5 at that speed). The EDF is operator-stick triggered
(`SLA_EDF_RISE` unchanged). It needs the lead's declaration before Manual can arm.

## Revision 7 (base profile, weighed mass): pending the lead's declaration

`Tools/slaaps/parameters/slaaps_vehicle.params`, 2026-11-23, `SLA_DATA_REV` 7, `SLA_DATA_STATE` 0. Revision 3 with one change:
`SLA_MASS` 1.979 kg (was the CAD figure 2.05 kg). The project lead confirmed on 2026-11-23 that the data sheet's mass and CG match the
real vehicle. The sheet's method for mass is "Scale", and the CG, 0.233 m from the tail end, is unchanged and now confirmed. Source:
`src/lib/slaaps/Master_Vehicle_Data_Sheet_Slaaps.xlsx` (SHA-256 `80becc8eb47b7a1a05b9f3c59e025a3b1d8826c75bc5bbad435b62ee86b89376`;
only cell B4 changed). In the firmware `SLA_MASS` scales Acceleration-mode force and is checked by the inertia validation. Manual
attitude control does not use it. The inertia tensor is still the CAD value taken at the CAD mass (3.5% heavier) and was not
re-measured.

The tunnel overlays (revisions 4 and 5) set no mass. Loaded after this file, they would carry the weighed mass under their old revision
numbers, so reissue them before they are used again.

## Revision 8 (launch profile C): pending the lead's declaration

`Tools/slaaps/parameters/slaaps_launch.params`, 2026-11-23, `SLA_DATA_REV` 8, `SLA_DATA_STATE` 0. Revision 6 with two changes:
`SLA_LAUNCH_AGE` 250 ms (the DroneCAN pitot publishes at 10 Hz, so 100 ms failed for part of every period), and `SLA_MASS` 1.979 kg
restated so that the load order does not matter. The gains are unchanged.

## Revisions 9 (base) and 10 (launch profile C): body correction, modeled values only, pending the lead's declaration

`slaaps_vehicle.params` (`SLA_DATA_REV` 9) and `slaaps_launch.params` (`SLA_DATA_REV` 10), 2026-11-23, both `SLA_DATA_STATE` 0. They are
revisions 7 and 8 with the body included in the canard model, at the lead's direction (2026-11-23: account for body lift; body diameter
85 mm at the canards). The derivatives of 2026-10-27 treated each canard as an isolated panel (aspect ratio 1.2, slope 1.742 /rad) with
its force 40 mm from the axis. By slender-body theory (Pitts, Nielsen and Kaattari):

| Effect | Pitch, yaw | Roll |
| --- | --- | --- |
| Body as a wall at the canard root: opposite canards act as one aspect-ratio-2.4 wing (slope 2.94 /rad) | x 1.69 | x 1.69 |
| Body upwash on the canards plus lift carried onto the body: K_W(B) = 1.36 at a/s = 0.411 (radius 42.5 mm, span 60.8 mm) | x 1.36 | none |
| Roll arm: force at 42.5 + 0.45 x 60.8 = 69.9 mm from the axis, not 40 mm | none | x 1.75 |
| **Total, applied** | **x 2.30** | **x 2.95** |

Body lift adds no roll: pressure on a round body acts through its axis, and the carried-over lift of an antisymmetric deflection cancels.
Scaled by the factor: `SLA_Cn_DFY`, `DFZ`, `DMP`, `DMY`, `DUP`, `DUY` (x 2.30); `SLA_Cn_DMR`, `DUR` (x 2.95); `SLA_x_M_SCALE` and
`SLA_x_SP_ACC` (x 2.30 pitch and yaw, x 2.95 roll); `SLA_x_RATE_P` and `RATE_I` divided by the same factors. The uncertainties stay 50%.
`SLA_Cn_SL_UNC`, `ATT_P` and the stick rates are unchanged. The allocator effectiveness (derivative x slope / moment scale) is
unchanged, so the net effect is rate gains lowered by 2.30 and 2.95: the design crossover is kept for canards that are that much
stronger. If the factors are wrong high, the loop is that much softer than designed. With these values, roll authority is 0.130 N m at
20 m/s and 0.203 N m at 25 m/s, against the measured 0.05 N m EDF reaction torque.

Not included: the canards' trailing vortices on the rear fins (they oppose a canard roll command and can cancel much of it at low
speed), the carried-over lift acting slightly aft of the canard, and any body or fin damping. The factors are modeled, not measured;
roll doublets (flight-test plan G4) are the check. The tunnel overlays (revisions 4 and 5) keep the isolated-canard values and, loaded
after the base file, would undo this correction under their old revision numbers.

## Revision 11 (launch profile C, SiK input age): pending the lead's declaration

`slaaps_launch.params`, 2026-11-23, `SLA_DATA_REV` 11, `SLA_DATA_STATE` 0. Revision 10 with one change, at the lead's direction:
`SLA_IN_AGE` 500 ms (base 300). The flight pilot link is the SiK radio. In its 33-minute soak (log 63), 4 input gaps exceeded the
280 ms D1 trigger (largest 336 ms), and two of the three holds faulted at their start (flight-test plan G0). At 500 ms, D1 starts 480 ms
after the last pilot sample, and that soak would have had no holds. Effects: a lost pilot is detected 200 ms later, and a pilot EDF
request lives 500 ms. The timing rules still hold (activation reserve 50 ms < 500 ms). Interim until the hold-start fault is fixed.

## Revision 12 (launch profile C, gate speed): pending the lead's declaration

`slaaps_launch.params`, 2026-11-23, `SLA_DATA_REV` 12, `SLA_DATA_STATE` 0. Revision 11 with one change, the lead's decision:
`SLA_LAUNCH_AS` 18 m/s indicated (was 20). Basis: the data sheet's launch speed (Launch_Spd 18 m/s, minimum speed 16, airfoil minimum 13,
all from aero tests). With the 40 m range limit, the gate opens about 4 m sooner. Modeled roll authority with the body is about 0.105 N m at
18 m/s, 2.1 times the 0.05 N m EDF reaction torque (isolated canards: 0.036 N m, below it). 18 m/s is inside the stability analysis's
18 to 40 m/s band (worst-case modeled damping 0.35). Indicated is about 0.89 times true at the site.

## Revision 13 (launch profile C, low gate): pending the lead's declaration

`slaaps_launch.params`, 2026-11-23, `SLA_DATA_REV` 13, `SLA_DATA_STATE` 0. Revision 12 with one change, the lead's decision:
`SLA_LAUNCH_AS` 13 m/s indicated (was 18). Reason: the launcher is a 3 ft vertical rail and the vehicle leaves it at about 5 m/s
(thrust to weight 2.5), so at 18 m/s it flew about 0.9 s and 11 m without attitude control. At 13 m/s the gate opens about 0.5 s after rail
exit, about 6 m up. Authority there is small, accepted by the lead as enough to help deflect: modeled roll authority with the body about
0.055 N m (1.1 times the 0.05 N m EDF torque), about 0.019 N m with isolated canards; pitch and yaw scale the same way, (13/25)^2 = 0.27 of
profile C's design authority. 13 m/s is the data sheet's airfoil minimum speed and inside the stability analysis's stable range (from about
10 m/s), near its low end, so expect a slow, lightly damped response. The EDF alone made the pitot read up to 5.9 m/s on the stand (log 61),
so the gate does not open on the rail.

## Revisions 14 (base) and 15 (launch profile C): new battery packs, pending the lead's declaration

`slaaps_vehicle.params` (`SLA_DATA_REV` 14) and `slaaps_launch.params` (`SLA_DATA_REV` 15), 2026-11-25, both `SLA_DATA_STATE` 0. They are
revisions 9 and 13 with the data sheet of 2026-11-25. Reason (lead): voltage sag on the old packs cut the EDF's thrust in the first flight
(log 66: about 21 N in flight, thrust to weight 1.07, pack 41.8 V falling to 36.7 V at 45 A). The vehicle now flies two Tattu R-Line 5.0
5S 2200 mAh 150C packs in series: 10S, so the voltage range (30 to 42 V), `SLA_EDF_VOLT` 42 and `BAT1_N_CELLS` 10 are unchanged.
Source: `src/lib/slaaps/Master_Vehicle_Data_Sheet_Slaaps.xlsx` (SHA-256 `3c84b8d93fef4c837804f869d9fbc2610b605cbccd07c9d2e36fb9127d99de77`).

| Quantity (sheet cell) | Revisions 9 and 13 | Revisions 14 and 15 | Parameter |
| --- | --- | --- | --- |
| Mass (B4, scale) | 1.979 kg | 2.238 kg | `SLA_MASS` |
| Thrust (C4, bench test) | 4.0 kg | 4.402 kg (43.17 N) | `SLA_EDF_T1..T4`, linear at 42 V |
| Length (D4) | 0.49 m | 0.5218 m | none |
| CG from the tail end (E4) | 0.233 m | 0.268 m | `SLA_CG_X` |
| Canard COP forward of CG (F4) | 0.166 m | 0.16373 m | pitch and yaw derivatives |
| IMU from the tail end (G4) | 0.268 m | 0.260 m | `EKF2_IMU_POS_X` -0.008 (was 0.035) |
| Rear fin COP aft of CG (H4) | 0.164 m | 0.170 m | fin model (not implemented) |
| Roll inertia (CAD Izz) | 0.0027886 | 0.0031219 kg m^2 | `SLA_I_XX` |
| Pitch, yaw inertia | 0.0337643 / 0.0337507 | 0.0431789 / 0.0432646 kg m^2 | `SLA_I_YY` / `SLA_I_ZZ` |
| Products of inertia | 8.4e-6 / 8.47e-5 / -7.7e-6 | 8.37e-5 / 9.7e-6 / -3.18e-5 kg m^2 | `SLA_I_XY/XZ/YZ` |
| Pack capacity | 1300 mAh (board, not in a file) | 2200 mAh | `BAT1_CAPACITY`, now in `slaaps_vehicle.params` |

The inertia is the CAD tensor rotated into body FRD as in revision 2 (same frame mapping; the rotation reproduces revision 2's values
from the old sheet exactly). Derived values, scaled from what each file carried (same method as revisions 2, 3 and 9; modeled, not measured):
- **Pitch and yaw canard moments:** `SLA_Cn_DMP`, `DMY`, `DUP`, `DUY` and `SLA_P,Y_M_SCALE` x 0.98633 (arm 0.16373 / 0.166). Forces and
  roll moments do not depend on the CG and are unchanged.
- **Rate loops:** `RATE_P` and `RATE_I` x I_new / I_old divided by the authority factor, and `SP_ACC` (0.7 x M_SCALE / I) x the inverse:
  roll x 1.1195, pitch x 1.2966 (1.2788 / 0.98633), yaw x 1.2997 (1.2819 / 0.98633) on the gains. Every loop keeps its design crossover
  and the integral ratio; `Tools/slaaps/stability_margin.py` (inputs updated) gives the same margins. `ATT_P` and the stick rates are unchanged.

| Value | Base revision 9 | Base revision 14 | Profile C revision 13 | Profile C revision 15 |
| --- | --- | --- | --- | --- |
| `SLA_Cn_DMP` / `DMY` | +-1.41813 | +-1.39874 | +-0.55395 | +-0.54637 N m/rad |
| `SLA_P,Y_M_SCALE` | 1.18795 | 1.17171 | 0.46405 | 0.4577 N m |
| `SLA_R_RATE_P` / `RATE_I` / `SP_ACC` | 0.02685 / 0.02685 / 130.39 | 0.03006 / 0.03006 / 116.47 | 0.06873 / 0.06873 / 50.93 | 0.07694 / 0.07694 / 45.50 |
| `SLA_P_RATE_P` / `RATE_I` / `SP_ACC` | 0.11348 / 0.09087 / 24.61 | 0.14713 / 0.11782 / 18.98 | 0.2905 / 0.23263 / 9.613 | 0.37665 / 0.30162 / 7.414 |
| `SLA_Y_RATE_P` / `RATE_I` / `SP_ACC` | 0.11348 / 0.09087 / 24.61 | 0.14749 / 0.1181 / 18.94 | 0.2905 / 0.23263 / 9.613 | 0.37755 / 0.30234 / 7.397 |

Both files pass the firmware's profile validators (`slaaps_profile_check` on the merged load order vehicle, trims, outputs, profile C):
Manual flight profile complete, as before.

Consequences for the launch (modeled, no drag unless stated): thrust to weight is **1.97**, not the 2.5 recorded on 2026-11-23. With the
0.4 s EDF rise, the vehicle leaves the 0.91 m rail about 0.74 s after full stick at about 4.1 m/s, and the 13 m/s indicated gate (14.6 m/s
true) opens about 1.85 s after full stick, 11 m up. The 0.05 N m EDF torque on the new roll inertia gives 16 rad/s^2, which reaches the
15 rad/s state limit (`SLA_R_MEAS_R`) about 0.94 s after rail exit, before the gate opens 1.1 s after rail exit (flight-test plan, log 66).

The ESC endpoint (full power by about 1720 us, log 61) is not resolved by this revision; the linear curve still assumes full thrust at
full command. The tunnel overlays (revisions 4 and 5) carry the old arm and inertia as well; reissue them before they are used again.

Launch method changed 2026-11-25 (lead): a shallow hand throw (about 30 to 45 degrees) with the EDF at full before release, and exhaust
vanes against the roll torque. No parameter changes: the launcher stage and the 13 m/s gate work the same for a throw. The rail
figures above describe revision 15 as written; the throw figures are in the flight-test plan.

## Revisions 16 and 17 (2026-11-25): rate limit 30 rad/s
Base revision 16 = revision 14, and profile C revision 17 = revision 15, with `SLA_R_MEAS_R`, `SLA_P_MEAS_R` and `SLA_Y_MEAS_R` 30 rad/s
(lead's decision; was 15). Profile C restates them so the load order does not matter. No other value changes.

These are validity bounds on the measured body rate. A rate above them is treated as bad state data: "control lost", canards held, EDF
off. 15 was a modeled starting value (`docs/PROJECT_CONTEXT.md`) with no analysis behind it. Both flights tripped it in roll:
- Log 66: from the EDF torque, 0.9 s after rail exit.
- Log 76 (first hand throw): the vehicle left the hand rolling at about 14 rad/s and tripped the limit 0.15 s after release.

Each trip cut the EDF in the air, and the 100 ms EDF stop added about +20 to +24 rad/s of roll. 30 is above both trips. It is well under
the gyro range: log 76 read 40 rad/s without clipping, and the ICM-45686 driver sets 4000 deg/s.

The only validator check is that the limit is positive (`VehicleConfiguration.cpp`); the parameter allows up to 100.
`slaaps_profile_check` was not run for this revision: no host toolchain was available on 2026-11-25. Run it on the merged load order
before declaring.

What it does not change, modeled:
- The canards still cannot stop a fast roll near the 13 m/s gate. Roll authority there is about 0.055 N m, so at most about
  18 rad/s^2 against 0.0031 kg m^2.
- The rate gains were analysed for a non-spinning vehicle. At 20 rad/s the 50 ms servo lag is about 1 rad of roll, so pitch and yaw
  corrections land well off-axis.
- A throttle cut from a 16 rad/s roll gives about 40 rad/s and still trips 30.
