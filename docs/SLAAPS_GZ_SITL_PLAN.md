# SLAAPS Gazebo SITL plan: stabilized Manual with QGC and a gamepad

Plan of 2026-11-28. Phase 0 passed the same day, and the project lead settled the open decisions (see Decisions).
The goal is a WSL-native, headed (graphical) Gazebo simulation of the SLAAPS airframe that flies the SLAAPS
stabilized Manual mode, with QGroundControl on Windows and a gamepad plugged into the Windows computer as the pilot
input.

The simulation proves the software path and gives the pilot practice. Its plant is modeled, so it does not qualify
gains or replace the flight-test plan ([SLAAPS_FLIGHT_TEST_PLAN.md](SLAAPS_FLIGHT_TEST_PLAN.md)).

## What already works

| Piece | State |
| --- | --- |
| WSL2 and display | Ubuntu 24.04.5, WSL 3.0.5, WSLg 1.0.79. 24 cores, 15 GB RAM. The Gazebo window opens. |
| Gazebo | Harmonic, `gz sim` 8.15.0 installed. |
| Stock baseline | `make px4_sitl gz_rc_cessna` with the Gazebo window ([SITL_WSL_SETUP.md](SITL_WSL_SETUP.md)). A `px4_sitl_default` build is in `~/.cache/slaaps-px4/build`. |
| Build on `/mnt/c` | `scripts/sitl/run_fixed_wing_sitl.sh` bind-mounts `build/` onto ext4. Reusable. |
| QGC link | Windows QGC to WSL UDP 18570; `scripts/sitl/get_wsl_network_info.sh` finds the address. |
| Pilot input | SLAAPS reads the QGC joystick over MAVLink (`SLA_IN_SOURCE 2`, pinned to QGC 255/190). QGC reads the gamepad on Windows and sends `MANUAL_CONTROL`, so no USB passthrough into WSL is needed. |
| Firmware target | `boards/px4/sitl/slaaps.px4board`: the default SITL build plus the SLAAPS module, lockstep on. |

## What is missing

1. **Simulated outputs (the main gap; done in Phase 2).** SLAAPS only drives drivers whose outputs are named `PWM_MAIN` (bank 0) or
   `PWM_AUX` (bank 1), and only when `SYS_AUTOSTART` is 22001 (`src/lib/mixer_module/SlaapsOutputPreparation.cpp:595`).
   Only `pwm_out`, `dshot` and `px4io` report their outputs to SLAAPS (`reportSlaapsInventory`). `gz_bridge` uses the
   names `SIM_GZ_SV` and `SIM_GZ_EC`, never reports, and its ranges are fixed at 0 to 1000, while SLAAPS works in
   microseconds (1100/1500/1900). Today Manual cannot be prepared in Gazebo at all.
2. **Gazebo model.** A teammate's Onshape model is in `models/slaaps_uav`, the only copy (decision 3). The old
   `models/research_vehicle` package is removed. `gz sdf -k` accepts the model with warnings, but it cannot fly yet.
   State on 2026-11-29:
   - Fixed: mass 2.238 kg on `base_link`, joint limits ±15°, joint position controllers, mesh paths (the Phase 3
     launcher puts `models/` on the resource path), and the EDF thrust size (`SIM_GZ_SL_EDF_K`, Phase 2/3).
   - Fixed 2026-11-29, the sensors:
     - All five were outside any link, with their own topics, so none reached PX4. The IMU, compass, barometer and
       GNSS now sit on `base_link` with the names `gz_bridge` reads (`imu_sensor`, `magnetometer_sensor`,
       `air_pressure_sensor`, `navsat_sensor`). The airspeed sensor `air_speed` sits on its own `airspeed_link`, as
       in PX4's stock airspeed model.
     - The IMU is at the CoM plus `EKF2_IMU_POS`. The author's IMU, compass, barometer and pitot noise values are
       kept. The GPS noise is dropped, because `gz_bridge` applies its own GPS error model.
     - The author's pitot noise element was not SDF, so it is now written in the SDF form. gz-sensors applies pitot
       noise in hPa before converting to Pa, so the author's 1.0 Pa is written as 0.01. Measured in PX4 held still:
       1.0 gave a 99 Pa spread (the pitot read about 10 m/s); 0.01 gives 0.97 Pa (0.8 m/s).
     - Result: PX4 receives all six sensor topics. Held still, the accelerometer reads (0.02, 0.05, -9.78) m/s².
       EKF2 aligns tilt and heading and has a 3D GPS fix. No sensor or estimator health errors remain. The pitot
       read +19.4 m/s just after the 20 m/s release, in the raw `airspeed` topic that SLAAPS launch detection reads.
       Neither this airframe nor the board's starts `airspeed_selector`, so `airspeed_validated` is absent on both.
     - The heading reads 95.7° with the nose facing world east (90°). The simulated compass field gives a magnetic
       heading of 92.6°, and EKF2 adds 3.1° of declination for the simulated location. The compass is mounted
       unrotated, so the offset comes from the simulated magnetic field, not from the model.
     - The only arming error left is in the "system" component: SLAAPS reports configuration fault 10
       (`NoCandidate`), meaning no SLAAPS profile was applied in these runs. Manual needs the Phase 4 data record
       first.
   - Fixed 2026-11-29, mass and frames (the project lead: the fin and rotor masses are measured and come out of the
     2.238 kg):
     - `base_link` now carries 1.803 kg with its CoM at x = 0.252 m and an inertia derived so the whole model sums
       to the data sheet: `SLA_MASS` 2.238 kg, CG (0.268, 0, 0) and the `SLA_I_*` tensor (body FRD, so I_xy and
       I_xz negate in the model's FLU frame). Reassembled, the model matches all three exactly. The children keep
       their own values: four fins 0.080 kg and the rotor 0.100 kg (measured), the pitot link 0.015 kg (PX4's stock
       placeholder).
     - Canard hinges turn about each fin's span (link Y, radially outward), so a positive angle is counter-clockwise
       seen from outboard, the sense the servo bench measured. The canard `LiftDrag` blocks no longer name the
       control joint: the fin link turns with its hinge, so the deflection is already in the angle of attack.
     - The rotor link is turned +90° about Y, so the motor model pushes along the nose (visual turned back). At
       744 rad/s the released plant gained speed at about 18.6 m/s², against 43.17 N / 2.238 kg = 19.3 m/s².
     - The tail fins stand at 45/135/225/315° (X pattern, from the fuselage mesh); their `LiftDrag` normals now
       point tangentially at each station. Before, all four pointed along ±Y, so the tail gave no pitch stiffness.
   - Decided by the project lead 2026-11-29 and built the same day:
     - Canard layout: X. The canards sit 40 mm from the centreline at 45°, canard 1 top right seen from behind,
       then clockwise, as in `docs/PROJECT_CONTEXT.md`; joint `servo_N` drives SLAAPS canard N+1, and the links are
       renamed `canard_1` to `canard_4`. The base link is derived again for the new fin positions.
     - Canard size: the model's fins (68.8 mm chord, 0.00568 m² per canard) are accurate to the vehicle. The data
       sheet's modeled canard derivatives assumed 0.003077 m² per canard (0.0506 × 0.0608 m), so they are
       smaller than this geometry implies; the vehicle record is unchanged.
     - EDF reaction, from flight log 76: when the EDF stopped from full throttle the roll rate rose 23.6 rad/s in
       about 80 ms, with no sustained roll torque while it ran (at most about 0.1 N·m). `momentConstant` is now 0.
       Gazebo returns the rotor's angular momentum to the airframe as the motor model spins it down, so the kick
       comes from the rotor's spin inertia, calibrated to 1.19e-4 kg·m² at the model's 744 rad/s full-thrust speed:
       measured in the plant the same way as in the log, the kick is 23.6 rad/s and peaks within 80 ms.
   - Still open:
     - Static stability. With the X layout the pitch-plane canard area is the same as before, so the released plant
       still pitches past vertical within about 1.5 s with the EDF off: by the model's own `LiftDrag` values the
       canards give about 0.0067 q of destabilizing moment per radian against 0.0050 q from the tail. The tail and
       fuselage values are the model's estimates, not measurements. If they are right, the vehicle relies on SLAAPS
       to stay nose-first.
     - Roll damping. After the kick the model's roll rate decays about four times faster than in log 76 (about
       2 /s against 0.5 /s).
3. **PX4 SITL airframe (done in Phase 3).** There was no `ROMFS/px4fmu_common/init.d-posix/airframes/22001_gz_slaaps`.
   The posix startup finds the airframe by `<id>_<model>`, and the ID must stay 22001 because of the check in item 1.
4. **SITL parameters (done in Phase 4).** The board values do not fit SITL:
   - `SLA_PWR_SRC 1` points at the PM08-CAN, but SITL only has `battery_simulator`.
   - `SLA_IN_INST` must name the SITL GCS MAVLink instance.
   - `SLA_DATA_STATE` is 0 at revision 16, so the flight configuration check refuses Manual. Decision 1: SITL
     declares its own synthetic record (Phase 4).
5. **Launch (done in Phase 3).** The canards have no authority at low speed (launch gate 18 m/s). The simulation must
   start the vehicle flying fast enough. Decision 2: air-start (Phase 3).

## Phases

### Phase 0: prove the input path on the stock Cessna (about 1 hour, no code)

- Run the headed Cessna and connect QGC.
- In QGC, enable and calibrate the gamepad under Joystick. Set `COM_RC_IN_MODE` to joystick.
- Check `listener manual_control_setpoint` and `mavlink status` (RX from 255/190).
- Optional: switch WSL to mirrored networking so QGC connects on localhost and the address never changes.

**Result 2026-11-28.** Stock Cessna (autostart 4003, `rc_cessna_0`) ran from the cached `px4_sitl_default` build
of 2026-09-15. No sudo was needed:
- PX4 ran from its own working directory (`-w ~/.cache/slaaps-px4/phase0`).
- That directory held a `gz_env.sh` pointing at the repo through the space-free symlink `~/slaaps-src`.
- The repo and the cached build were not modified.
- `px4-rc.gzsim` expands model and world paths unquoted, so a path with spaces breaks it.

Observed:
- The Gazebo window stayed invisible on this run (a taskbar entry only): WSL 2.7.3 fell back to copy mode
  (microsoft/WSL#40618). After WSL was updated to 3.0.5 the same day, the window opens.
- QGC Daily auto-connected through its saved link "PX4 WSL SITL" (172.22.46.83:18570). Windows firewall rules
  already allowed QGC.
- MAVLink instance 0 saw a GCS heartbeat; `commander check` reported OK.
- `MANUAL_CONTROL` from 255/190 arrived at 25 Hz (`manual_control_setpoint` valid, `data_source` 2).
- QGC used a DualSense Wireless Controller (calibrated, mode 2). `COM_RC_IN_MODE` was already 1.
- Open: `telemetry_status` showed more lost than received messages from the GCS (1530 lost against 1342 received).
  The 25 Hz input rate was unaffected. Check whether the other QGC links cause it.
- Stick sweep with the controller in hand: roll, pitch, yaw and throttle each reached -1.000 and +1.000 in
  `manual_control_setpoint` (128 samples over 15 s, source 255/190).

Phase 0 passed.

### Phase 1: Gazebo model `slaaps`

Decision 3: the teammate's model in `models/slaaps_uav` is corrected in place. Its meshes
(`fixed_structure.stl`, `fin.stl`, `impeller.stl`, mm, scale 0.001) stay as the visuals, with URIs
`model://slaaps_uav/...`.

- Base link from the data sheet (`SLA_MASS`, `SLA_CG_*`, `SLA_I_*`), converted from body FRD to the Gazebo frame.
- Four canard links on revolute joints at the X positions, each with a `JointPositionController`. Joint limits from
  `SLA_Cn_DEF_MAX` (15 deg), slew rate from `SLA_Cn_RISE/FALL`.
- Aerodynamics: one `LiftDrag` per canard, plus the fixed rear fins and the body, using the modeled derivatives from
  data revisions 9/10 onward ([SLAAPS_DATA_RECORD.md](SLAAPS_DATA_RECORD.md)). Label all of it modeled.
- EDF: a thrust source along body X matched to the `SLA_EDF_T` curve, with the 0.55 N m reaction torque. Either a
  calibrated `MulticopterMotorModel` or a small custom plugin.
- Sensors: IMU (with the `EKF2_IMU_POS` offset), magnetometer, barometer, GNSS and airspeed.
- Acceptance: `gz sdf -k` passes; total mass and inertia match the sheet.

### Phase 2: SLAAPS output banks in `gz_bridge` (the key code change)

As built (2026-11-29), enabled by `CONFIG_SLAAPS_GZ_OUTPUTS` in `boards/px4/sitl/slaaps.px4board`:

- `GZMixingInterfaceSlaaps` (`src/modules/simulation/gz_bridge`) is one output bank. Two are created: `PWM_MAIN`
  (8 channels, PX4IO timer groups) and `PWM_AUX` (9 channels, 6X FMU timer groups). Each owns its `MixingOutput` and
  reports to SLAAPS (`reportSlaapsInventory`) as `pwm_out` and `px4io` do, so preparation, commands, handled
  acknowledgements and recovery take the real path. Channel rates come from `PWM_<bank>_TIMn`, read once at start
  like the board drivers (the settings need a reboot).
- The banks exist only on the dedicated airframe (`SYS_AUTOSTART` 22001). There, `gz_bridge` starts none of its stock
  `SIM_GZ_*` outputs, so they cannot drive anything whatever their functions are.
- `pwm_out_sim` also uses the `PWM_MAIN` prefix and always starts in SITL. In this build it never claims a SLAAPS bank
  (`excludeSlaapsBank`); a second bank endpoint would end the real owner's lifetime.
- The `PWM_MAIN_*` and `PWM_AUX_*` parameters come from `Tools/slaaps/configuration/generate_native_pwm_metadata.py`
  through `src/modules/simulation/pwm_out_sim/CMakeLists.txt`, as in the native test target. The board's
  `slaaps_outputs.params` therefore loads unchanged.
- Pulses become plant commands in `SlaapsGzConversion.hpp`, the inverse of the SLAAPS mappings:
  - Canard: the channel's MIN/CENT/MAX (equal to the corrected `SLA_Cn_PWM_NEG/CTR/POS`) map to
    ±`SLA_Cn_DEF_MAX`, honoring the reversed mask. No pulse means the servo holds its position.
  - EDF: no pulse or a pulse at or below MIN stops the motor. Otherwise the normalized command gives the `SLA_EDF_T`
    thrust, and the rotor velocity command is `w = sqrt(thrust / k)` with `k = SIM_GZ_SL_EDF_K`. That parameter must
    equal the model's `motorConstant`. It defaults to 0 (unconfigured), and then any EDF command above the stop pulse
    is not handled and the motor stays stopped.
- Plant topics are the stock ones, mapped by function: canard n drives joint `servo_<n-1>` on
  `/model/<model>/servo_<n-1>`, and the EDF is motor 0 on `/<model>/command/motor_speed`. One shared publisher set
  serves both banks, because a gz-transport node cannot advertise a topic twice.
- As on the board's drivers, a channel that a write does not carry gets no pulse, and a write is handled only if every
  published command succeeded.
- Host tests: `Tools/slaaps/configuration/GzOutputConversionTest.cpp` round-trips every canard and EDF command
  against `canardPulse()` and `commandToThrust()`.
- Consequence for Phase 1: at the model's current `motorConstant` 7.8e-5, full `SLA_EDF_T` thrust (43.17 N) needs only
  744 rad/s. That value works if `SIM_GZ_SL_EDF_K` is set to match; the about 1950 N figure assumed 5000 rad/s.

**Result 2026-11-29.**
- Host tests: `Tools/slaaps/verify_configuration.py` passed with 4598 checks in each of the debug, release and
  sanitized builds. The changed C/C++ files pass the astyle check.
- Native build: `Tools/slaaps/build_native.py` gave NATIVE LINK PASS (`/var/tmp/slaaps-native-u2u13_bs`).
- Surrogate run: airframe 22001, headless, with the stock `rc_cessna` as the plant. It used a scratch airframe and
  the board's `slaaps_vehicle`, `slaaps_canard_trims` and `slaaps_outputs` parameters.
  - The stock gz outputs did not start, and `pwm_out_sim` claimed no bank.
  - Both banks reported. `PWM_MAIN` drove MAIN1-8 and `PWM_AUX` drove AUX1-4, as the board's timer settings give.
  - After `SLA_CFG_APPLY`, SLAAPS reported `routing_fault=0` and `inventory_fault=0`.
  - Disarmed, the EDF stop frame was written and handled, and the motor got 0 rad/s.
- Servo bench on canard 1:
  - Activation replies came in 4 to 20 ms (limit 35 ms).
  - Each bank acknowledged every command one 4 ms simulation step after it was published, and every write was
    handled (2346 of 2346 on `PWM_MAIN` in the final run).
  - The Gazebo `servo_0` command followed the stick, up to ±0.210 rad. That is 12.04°: the ±0.8 bench travel of
    15° after whole-microsecond rounding.
- Finding 1, fixed:
  - Under lockstep the POSIX HRT thread could sleep through newly queued work for up to 1 s. Every interval-scheduled
    work item then paused together, including the SLAAPS supervisor and both banks.
  - The supervisor's next routing capture then found both bank reports about 1 s old (stale) and cancelled the session.
  - `platforms/common/work_queue/hrt_thread.c` now wakes every 1 ms under lockstep, as it already did on QURT. This
    affects every lockstep SITL build. The board is not affected, because it has real timer interrupts.
- Finding 2, open, for Phase 4: the bench's first command waits for the next pilot sample.
  - In the logged run it was published 36 ms after activation, against the 40 ms `SLA_BN_FIRST_US` budget.
  - With 25 Hz input (QGC's rate and the test sender's), 4 of 6 entries failed with worker status `OutputRejected`.
    The one instrumented failure missed the first-command deadline with no acknowledgement. One failure with an 80 ms
    budget was not instrumented, so a larger budget is not yet shown to be enough.
  - The one entry with 50 Hz input ran.
  - Phase 4 must settle the SITL input rate and first-command budget, and check the Manual budgets the same way.
  - Phase 4 found the likely cause (see Phase 4 Results): SLAAPS published two permission decisions at one
    simulation time, and a bank that read both dropped its permission. With that fixed, Manual ran 4 of 4 at 25 Hz.
    The bench has not been rerun since the fix.
- Not yet run: EDF bench and Manual. They need the Phase 4 power and data-record settings and the Phase 1 model.

### Phase 3: startup and launcher

As built (2026-11-29):

- **Airframe** `ROMFS/px4fmu_common/init.d-posix/airframes/22001_gz_slaaps`:
  - Sets `VEHICLE_TYPE slaaps` (which runs `rc.slaaps_apps`), `PX4_SIMULATOR=gz` and `SIM_GZ_EN 1`.
  - Attaches PX4 to the model `slaaps_uav_0` in the world `slaaps_launch`.
  - Sets `SIM_GZ_SL_EDF_K` to 7.8e-5, the `motorConstant` in the model's SDF. Change the two together.
- **World** `worlds/slaaps_launch.sdf`, on the PX4 default world's settings.
  - The air-start has two steps, because PX4 must see the vehicle at rest while the estimator aligns and the pilot
    arms.
  - Hold: the model `slaaps_uav_0` starts 150 m above the ground (50 m until 2026-11-30), held by a `DetachableJoint` to a fixed launch post.
  - Release: on `/slaaps/air_start/release` the joint detaches. A new Gazebo system then sets 20 m/s along the nose
    for three physics steps (`src/modules/simulation/gz_plugins/air_start`).
  - Height and speed are scenario settings, not vehicle data.
- **Launcher** `scripts/sitl/run_slaaps_gz.sh`:
  - Needs no sudo. It runs the newest build from `Tools/slaaps/build_native.py`, or `--build DIR`.
  - Reaches the checkout through a space-free link, starts Gazebo with the project world (a window unless
    `--headless`), then PX4. The PX4 shell runs in the terminal unless `--daemon`.
  - `--params FILE` applies QGC parameter files at every start, after the airframe; later files win.
  - `run_slaaps_gz.sh release` releases the vehicle.
  - It does not use the bind-mount route of `run_fixed_wing_sitl.sh`, because that needs sudo. The target
    `make px4_sitl_slaaps gz_slaaps` exists, but it cannot start the project world.
- `Tools/slaaps/build_native.py` now stages the SITL airframes and the plugin.

**Result 2026-11-29.**
- Native build `/var/tmp/slaaps-native-jmjk2zua` passed. The plugin passes the astyle check and the launcher passes
  shellcheck.
- Run from the checkout path (which has spaces), headless, with `slaaps_vehicle`, `slaaps_canard_trims` and
  `slaaps_outputs`:
  - PX4 started on 22001 and attached to `slaaps_uav_0` in `slaaps_launch`.
  - Both banks reported, and after `SLA_CFG_APPLY` SLAAPS showed `routing_fault=0`.
  - Each canard topic and the motor topic has the bank as publisher and the model's controller as subscriber.
- Hold and release:
  - The vehicle held at (0, 0, 50) m.
  - On release the joint detached, and Gazebo's log shows the air-start.
  - The vehicle left along its nose at 18.4 m/s, then 17.5 m/s, measured over the first two seconds in wall-clock
    samples. It slowed with drag and fell, since nothing was flying it.
- PX4 gets no sensor data from the model yet: no accelerometer, gyro, barometer, compass or GPS (Phase 1). It cannot
  arm until the model is fixed.
- The board parameter files include CAN settings that SITL does not have (`UAVCAN_*`). PX4 reports them as not
  found, which is harmless. Phase 4's overlay replaces the board-only values.
- Stock Cessna baseline, rechecked with the lockstep timer change on `px4_sitl_default` built from the same tree: it
  armed, took off automatically, climbed to 30 m and loitered at 30 ± 0.3 m and about 14.5 m/s.
- Not yet tried: the Gazebo window, and QGroundControl and the gamepad on this world.

### Phase 4: SITL parameter overlay `Tools/slaaps/parameters/slaaps_sitl.params`

Loaded on top of `slaaps_vehicle.params` and `slaaps_outputs.params`. Every override is commented as SITL-only.

- Data record (decision 1): a separate synthetic record, `SLA_DATA_REC 20261128`, `SLA_DATA_REV 1`,
  `SLA_DATA_STATE 1`, declared for the simulated vehicle only. Its values are the data sheet as the Gazebo model
  represents it; nothing in it is measured. The vehicle record 20261110 is unchanged, and the overlay is never
  loaded on the board.

- Power: source and ID matching `battery_simulator`, `BAT1_N_CELLS 10`, and a drain floor so the voltage stays
  inside 30 to 42 V (`SLA_PWR_VMIN/VMAX`).
- Input: `SLA_IN_INST 0` (the UDP GCS instance), `SLA_IN_SYS 255`, `SLA_IN_COMP 190`.
- `SLA_FLT_STAGE 1` (captive stage).
- The single-estimator settings the board needed: `EKF2_MULTI_IMU` and `EKF2_MULTI_MAG` 0, `SENS_IMU_MODE` and
  `SENS_MAG_MODE` 1.

As built (2026-11-29):

- `Tools/slaaps/parameters/slaaps_sitl.params`, loaded last with the launcher's `--params`. Overrides: the synthetic
  record above; `BAT1_SOURCE 0`, `BAT1_N_CELLS 10`, `SLA_PWR_SRC 0`, `SLA_PWR_INST 0`, `SLA_PWR_ID 1`. The input and
  stage values match the board and are restated. The estimator settings are already in the board files, so the
  overlay does not repeat them.
- Power: `battery_simulator` publishes battery 1 (instance 0, id 1) with source 0, and only while `BAT1_SOURCE` is
  0; the board sets 1 for the PM08-CAN. Ten cells at PX4's default 3.6 to 4.05 V give 36 to 40.5 V, inside 30 to
  42 V, and `SIM_BAT_MIN_PCT` (default 50) stops the drain at 38.25 V. No drain parameter was needed.
- Operator procedure, as on the board: disarmed, set `SLA_CFG_KIND 1`, wait for it to take effect (a few seconds),
  then increase `SLA_CFG_APPLY`. Changing both at once makes SLAAPS validate the old scope and then discard it
  (fault 10). Then select SLAAPS Manual with the sticks centred and throttle low, and arm.
- Fix in `src/modules/slaaps/Slaaps.cpp`: the supervisor no longer republishes an unchanged permission decision at
  the same instant under a new sequence. Lockstep SITL can run the supervisor twice at one clock value; each bank
  rejects a new decision sequence that carries no later decision time, so a bank that read both copies lost its
  permission, and SLAAPS dropped Manual about 100 ms after arming ("control lost, canards hold, EDF ramping off",
  worker `OutputRejected` at the frame deadline). On the board the clock always advances between cycles, so this
  never triggers there; a changed decision is still published as before.

Results (2026-11-29, held on the post):

- With the overlay and the profile applied, SLAAPS reports Manual available (captive), power bound at 40.5 V, and
  pinned input. Commander arms without force-arm; both banks reply to activation in 4 ms (limit 30 ms).
- Before the fix, Manual dropped after arming in about half of the runs, at 25 and 50 Hz alike. The input, attitude,
  rate and battery samples were all on time (largest gaps 24, 8, 8 and 12 ms); the failing bank had read a
  permission with sequence advanced and decision time unchanged.
- After the fix: 6 of 6 runs at 50 Hz and 4 of 4 at 25 Hz held Manual until the script disarmed.
- With the X-layout model: 5 of 6 runs at 25 Hz held. In the one drop, neither bank acknowledged a frame valid for
  28 ms (both normally answer in 4 to 8 ms), with no repeated permission; WSL had restarted shortly before. Open:
  the frame validity (`SLA_STATE_AGE` 40 ms from the attitude sample) leaves little slack for a host stall in SITL,
  where Gazebo keeps stepping while PX4 threads wait.
- Stick sweep at 25 Hz while armed: full roll stick drives canard 1 to about -10 deg and canard 3 to about +6 deg,
  following the stick with a rate controller's lag and reversing with it.
- Host suite 4598 checks in each of debug, release and sanitized: pass. Native `verify_native.py` on the wall-clock
  test build `/var/tmp/slaaps-native-3qmecvwb` (evidence `/var/tmp/slaaps-native-runtime-vz1pnqyb`): pass, including
  7157 supervisor, 6320 control and 2744 mixer-output checks. The clean SITL build `/var/tmp/slaaps-native-u89emi4_`
  held Manual in 3 of 3 runs at 25 Hz.

### Phase 5: fly it

- Air-start the vehicle (decision 2).
- In QGC, select the SLAAPS Manual mode and arm.
- Centre the sticks with low throttle to enter. Check that stick input deflects the canards and the attitude hold
  works, then fly.
- Check `slaaps status` (activation reply times, banks received) and review the ulog.

First attempts (2026-11-29, scripted centred sticks at 25 Hz, throttle low, so the EDF stayed off; held 50 m up, released
at 20 m/s):

- Timing fix first. Two Manual sessions dropped with the frame expired and neither bank's acknowledgement in. With 4 ms
  physics steps the 10 ms supervisor and bank cycles ran at 12 and 20 ms, frames were valid for only 28 ms, and a
  bank could poll past the end of the frame it held. `worlds/slaaps_launch.sdf` now steps at 1 ms: commands every
  10 ms as configured, valid 32 to 34 ms, both banks acknowledging within 1 ms, and 6 of 6 sessions held.
- `slaaps_sitl.params` no longer restates `SLA_FLT_STAGE`, so the chosen profile sets the flight stage.
- Run A, vehicle file only (captive stage, gains modeled at 40 m/s): SLAAPS stayed engaged after release and pushed
  nose-down with all four canards (the bench's stick-forward pattern; checked against the X-layout geometry). The
  pitch-up still grew: 5.8 deg at 0.5 s, 44 deg at 1.0 s, past vertical at 1.4 s; commands were only -0.09 at 0.5 s
  and about -0.65 by 1.8 s. SLAAPS's state monitor (worker `ControlRejected`, `ManualWorker.hpp:241`) ended the session
  at about 2.2 s.
- Run B, flight configuration (`slaaps_launch.params` rev 17: launcher stage, gains modeled at 25 m/s): "launch
  airspeed reached, attitude authority on" at release. The higher gains slowed the start (5.5 deg at 0.6 s against
  10.8), but all four canards reached their 0.8 limit (12 deg) by 1.1 s, the pitch passed vertical at about 1.6 s, and
  the monitor ended the session at about 2.5 s.
- Reading: once the body angle of attack exceeds the canards' 12 deg travel, canards ahead of the CG cannot make a
  nose-down moment, so the loop has to catch the divergence in the first few tenths of a second. With the model's
  aerodynamics (statically unstable by its own tail and fuselage estimates; divergence e-folding in about 0.3 s) and
  the record's gains, it does not. Whether the vehicle is this unstable depends on the tail and fuselage values,
  which are estimates.

Aerodynamics brought in line with the data record (2026-11-29), and Phase 5 again:

- Model: canard lift slope 1.742 /rad (the record's finite-wing value, aspect ratio 1.20; was 4.5) and tail fins
  0.499 /rad by the same method at the measured planform (about 40 x 125 mm, aspect ratio 0.32; was 3.5). The body's
  lift, 0.5 /rad at the CG with no moment, is replaced by slender-body lift at the nose and at the EDF-duct flare.
  The steady EDF reaction torque is the measured 0.05 N m (stand 2026-11-23, constant across throttle; log 66),
  matched at full thrust (`momentConstant` 0.00116); the earlier note that log 76 showed none was wrong, it only
  bounds it below about 0.1 N m. All modeled, not measured, except the torque.
- Estimate: neutral point about 0.35 m, about 84 mm ahead of the 0.268 m CG. Plant-only release, EDF off: pitches up
  to about 88 deg by 1.0 s (about 1.5 s before the correction).
- Candidate tail (not built, aerodynamics only; `aero_update.py ... bigtail` in the test kit): 110 mm exposed span x
  125 mm chord per fin, lift slope 1.32 /rad, estimated neutral point about 26 mm behind the CG (5% margin).
  Plant-only, EDF off: the nose follows the descending flight path (stable).
- Test sender on its own system ID (245) with `SLA_IN_SYS` pinned to it: a QGroundControl instance on the same
  simulation was also sending MANUAL_CONTROL as 255/190 (throttle low), which interleaved with the script's throttle
  and made the EDF command jump between 0 and 0.28.
- Phase 5, flight configuration, EDF at full before release:
  - Candidate tail: SLAAPS held the vehicle for the whole powered flight. The EDF torque rolled it to -74 deg by
    0.8 s; SLAAPS rolled it back through level by 2.2 s and held roll within about 20 deg, and held pitch at 10 to
    17 deg nose-down without divergence (canards 0.2 to 0.5). Hands-off it accelerated to 78 m/s on that attitude
    and reached the ground about 3 s after release, 50 m below.
  - As-built tail: roll diverged first (-4.4 rad/s at 0.5 s, -16 rad/s by 1.3 s, canards saturated), as the data
    record predicts: isolated-canard roll authority about 0.044 N m at 20 m/s against the 0.05 N m EDF torque.

Enlarged tail fins and drag (2026-11-29):

- The project lead decided to enlarge the tail fins. The model's tail is now 110 mm exposed span x 125 mm chord per
  fin (lift slope 1.321 /rad by the record's method; estimated neutral point about 26 mm behind the CG), drawn as flat
  plates over the original mesh. Their added mass is not yet known and is not modeled.
- Zero-lift drag through Gazebo's AdvancedLiftDrag, CD0 only: CD0 0.362 on the 85 mm body section (CD*S 0.00206 m^2),
  a component build-up at 25 m/s (fuselage 0.000647, canards 0.000444, enlarged fins 0.000778, plus 10%). Estimated,
  not measured: 0.8 N at 25 m/s, 2.0 N at 40 m/s. Checked in the plant: at full EDF the forward specific force fell
  from 19.1 to 16.3 m/s^2 by about 72 m/s, against 16.4 predicted. The EDF thrust lapse with airspeed is still not
  modeled, so the speed keeps building at full throttle.
- Scripted runs need QGroundControl's joystick off: PX4 keeps the first MAVLink stick source, so a connected QGC
  wins over the test sender whatever its system ID or MAVLink instance.
- Phase 5, flight configuration, EDF at full before release: SLAAPS held the vehicle until it reached the ground about
  3.2 s after release. The EDF torque rolled it to -76 deg by 1.1 s and SLAAPS brought it back to level by 2.9 s; pitch
  held at 12 to 13 deg nose-down (canards below 0.5); 74 m/s at 2.9 s.

EDF thrust lapse, higher start, first flight-path test (2026-11-30):

- EDF thrust lapse with airspeed: a Gazebo system (`src/modules/simulation/gz_plugins/edf_inflow`) applies the
  momentum-theory ram drag, so the net thrust is Ts * (1 - V / Ve) with Ve = sqrt(Ts / (rho * Ae)). Exhaust area
  0.00473 m^2 (90% of the impeller's swept area; the nozzle is not in the model), so at full throttle about 30.7 N
  remains at 25 m/s and 23.2 N at 40 m/s. Modeled, not measured; log 76 suggests the installed thrust may be lower.
- The launch world holds the vehicle 150 m up: from 50 m a full-thrust flight lasted about 3 s.
- The launcher selects Mesa's D3D12 driver and the NVIDIA adapter under WSL, so the window renders on the GPU;
  `SLAAPS_GZ_CPU=1` keeps the CPU renderer.
- Phase 6 test `scripts/sitl/slaaps_flight_path_test.py`, first full run: FAIL (4 of 9 checks pass). Released at full
  thrust, SLAAPS caught the EDF roll (-88 deg at 1 s, back to -12 deg by 3 s) and held pitch at 13 to 17 deg
  nose-down. The lapse limited the speed to 52 m/s at 3 s and 69 m/s at 7 s (74 m/s at 2.9 s before). The vehicle
  descended the whole time and reached the ground 8 s after release; SLAAPS Manual ended there. The pitch-up input
  (-0.5 for 2.5 s) raised the nose only 4 deg, and hands-off roll drifted from -12 to +64 deg between 3 and 7 s. The
  roll checks after 8 s pass on the ground and mean nothing. Estimate: at 50 m/s the modeled thrust is about 18 N
  against 21.9 N weight, so with no wing the vehicle cannot hold height at that speed on any attitude; the test's
  height criterion needs a lower throttle or a different profile. Not changed without the lead.

### Phase 6: repeatable check

- `scripts/sitl/slaaps_flight_path_test.py` (2026-11-30): starts headless, arms on the post, releases at full thrust,
  flies a fixed stick profile as a pinned MAVLink pilot (system 245) and checks the log. First run: FAIL, see Phase 5.
- A headless smoke test using pymavlink: send `MANUAL_CONTROL`, enter Manual, and check that canard joint angles
  follow the sticks and that the bank-handled evidence is present.
- Optionally add it to CI later.

## Done when

- The Gazebo window shows the SLAAPS model and QGC shows it live.
- SLAAPS Manual arms through Commander without force-arm.
- The gamepad sticks deflect the canards in Gazebo, and attitude holds hands-off.
- Losing pilot input (stopping QGC) triggers the D1 recovery exactly as on the board
  ([SLAAPS_RECOVERY_POLICY.md](SLAAPS_RECOVERY_POLICY.md)).
- The stock Cessna baseline still runs unchanged.

## Risks

- **Modeled plant.** Aerodynamics and the EDF model are modeled, not measured.
- **Timing.** Lockstep should make the activation budgets more repeatable than the wall-clock native verifiers, which
  fail intermittently on WSL. In the Phase 2 bench runs the banks replied in 4 to 16 ms (4 ms simulation steps). Under
  lockstep the POSIX HRT thread could stall all interval-scheduled work for up to 1 s; that is fixed (Phase 2 result).
  Re-check against the Manual budgets in Phase 5.
- **Rendering.** Fixed 2026-11-30: the launcher selects the D3D12 GPU driver. Before: the window opens since the WSL
  3.0.5 update, but on 2026-11-28 the Gazebo GUI still rendered on the CPU: it loaded Mesa's software renderer and none of WSL's D3D12 GPU libraries. That is slower, and moving it
  to the GPU is still open.

## Decisions (project lead, 2026-11-28)

1. **Data record in SITL.** SITL gets a separate synthetic data record, declared in the SITL overlay (Phase 4). The
   vehicle record is unchanged. Not chosen: waiting until revisions 16/17 are declared Calibrated.
2. **Launch method.** Air-start at about 20 m/s (Phase 3). Not chosen: an emulated hand-throw or a rail fixture.
3. **Model location.** The teammate's Onshape model stays in the project directory as `models/slaaps_uav`, the only
   copy, attached with `PX4_GZ_MODEL_NAME` (Phases 1 and 3). The old `models/research_vehicle` package is removed.
   Revised the same day: the first version kept the model in `models/research_vehicle`. Not chosen: a fork of the
   `PX4-gazebo-models` submodule.

## Estimate

Phases 0 to 4: about 2 to 4 working days. Phase 2 is the largest.
