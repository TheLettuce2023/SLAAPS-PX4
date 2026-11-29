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

1. **Simulated outputs (the main gap).** SLAAPS only drives drivers whose outputs are named `PWM_MAIN` (bank 0) or
   `PWM_AUX` (bank 1), and only when `SYS_AUTOSTART` is 22001 (`src/lib/mixer_module/SlaapsOutputPreparation.cpp:595`).
   Only `pwm_out`, `dshot` and `px4io` report their outputs to SLAAPS (`reportSlaapsInventory`). `gz_bridge` uses the
   names `SIM_GZ_SV` and `SIM_GZ_EC`, never reports, and its ranges are fixed at 0 to 1000, while SLAAPS works in
   microseconds (1100/1500/1900). Today Manual cannot be prepared in Gazebo at all.
2. **Gazebo model.** On 2026-11-28 a teammate's Onshape model (`slaaps_uav`) replaced `models/research_vehicle` in the
   working tree, and decision 3 keeps it there. `gz sdf -k` accepts it with warnings, but it cannot fly yet:
   - Its mesh URIs (`model://slaaps_uav/...`) do not match the folder, and `models/` is on no resource path.
   - The magnetometer, barometer and GNSS sit under `<model>`, not a link, so Gazebo drops them. `gz_bridge` needs
     `air_pressure_sensor` and a `navsat` sensor on `base_link`, and `air_speed` on an `airspeed_link`.
   - Mass 1.979 kg and the old CAD inertia, against the current sheet (2.238 kg, the `SLA_I_*` tensor, CG 0.268 m).
     Joint limits ±12°, against `SLA_Cn_DEF_MAX` 15°.
   - The canard joints turn about the fuselage X axis instead of each fin's span.
   - The rotor link is unrotated, so the motor model pushes along body Z. `k = 7.8e-5` at 5000 rad/s gives about
     1950 N, against 43.17 N at the top of the `SLA_EDF_T` curve.
   - There are no joint position controllers.
3. **PX4 SITL airframe.** There is no `ROMFS/px4fmu_common/init.d-posix/airframes/22001_gz_slaaps`. The posix startup
   finds the airframe by `<id>_<model>`, and the ID must stay 22001 because of the check in item 1.
4. **SITL parameters.** The board values do not fit SITL:
   - `SLA_PWR_SRC 1` points at the PM08-CAN, but SITL only has `battery_simulator`.
   - `SLA_IN_INST` must name the SITL GCS MAVLink instance.
   - `SLA_DATA_STATE` is 0 at revision 16, so the flight configuration check refuses Manual. Decision 1: SITL
     declares its own synthetic record (Phase 4).
5. **Launch.** The canards have no authority at low speed (launch gate 18 m/s). The simulation must start the vehicle
   flying fast enough. Decision 2: air-start (Phase 3).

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

Decision 3: the teammate's model in `models/research_vehicle` is corrected in place. Its meshes
(`fixed_structure.stl`, `fin.stl`, `impeller.stl`, mm, scale 0.001) stay as the visuals, with URIs
`model://research_vehicle/...`.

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

- Add `GZMixingInterfaceSlaaps` with two outputs named `PWM_MAIN` (4 canards) and `PWM_AUX` (AUX1 EDF), enabled by a
  new `CONFIG_SLAAPS_GZ_OUTPUTS` in `boards/px4/sitl/slaaps.px4board`.
- Report outputs to SLAAPS (`reportSlaapsInventory`) as `src/drivers/pwm_out/PWMOut.cpp:217` does, so preparation,
  first command, handled acknowledgement and recovery run through the real path.
- Inside the bridge, convert microseconds to canard angle (`SLA_Cn_PWM_NEG/CTR/POS` to +-`SLA_Cn_DEF_MAX`, honoring
  the reversed mask) and microseconds to EDF thrust (1000 to 2000 us, zero means stop).
- Define the `PWM_MAIN_*` and `PWM_AUX_*` parameters with
  `Tools/slaaps/configuration/generate_native_pwm_metadata.py`, as the native test target already does in
  `src/modules/simulation/pwm_out_sim/CMakeLists.txt`.
- Leave the stock `SIM_GZ_*` outputs unassigned so there is never a second output owner.
- This touches safety-relevant output code: host tests and a native run are required.

### Phase 3: startup and launcher

- `ROMFS/px4fmu_common/init.d-posix/airframes/22001_gz_slaaps` sets `VEHICLE_TYPE slaaps` (which runs
  `rc.slaaps_apps`), `PX4_SIMULATOR=gz` and `SIM_GZ_EN 1`.
- A world `slaaps_launch.sdf` that air-starts the vehicle (decision 2): airborne at about 20 m/s, above the 18 m/s
  launch gate.
- `scripts/sitl/run_slaaps_gz.sh` reuses the bind-mount logic of `run_fixed_wing_sitl.sh` and runs
  `make px4_sitl_slaaps gz_slaaps`.
- Model path: `px4-rc.gzsim` only spawns from the upstream `Tools/simulation/gz/models` submodule. Instead the
  launcher starts `gz sim` with the project world and model, and PX4 attaches with `PX4_GZ_MODEL_NAME`, a path the
  script already supports.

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

### Phase 5: fly it

- Air-start the vehicle (decision 2).
- In QGC, select the SLAAPS Manual mode and arm.
- Centre the sticks with low throttle to enter. Check that stick input deflects the canards and the attitude hold
  works, then fly.
- Check `slaaps status` (activation reply times, banks received) and review the ulog.

### Phase 6: repeatable check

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
- **Timing.** Lockstep should make the activation budgets (6500/5000 us) more repeatable than the wall-clock native
  verifiers, which fail intermittently on WSL. Re-check this.
- **Rendering.** The window opens since the WSL 3.0.5 update, but on 2026-11-28 the Gazebo GUI still rendered on
  the CPU: it loaded Mesa's software renderer and none of WSL's D3D12 GPU libraries. That is slower, and moving it
  to the GPU is still open.

## Decisions (project lead, 2026-11-28)

1. **Data record in SITL.** SITL gets a separate synthetic data record, declared in the SITL overlay (Phase 4). The
   vehicle record is unchanged. Not chosen: waiting until revisions 16/17 are declared Calibrated.
2. **Launch method.** Air-start at about 20 m/s (Phase 3). Not chosen: an emulated hand-throw or a rail fixture.
3. **Model location.** The teammate's Onshape model replaces `models/research_vehicle` and stays in the project
   directory, attached with `PX4_GZ_MODEL_NAME` (Phases 1 and 3). Not chosen: a fork of the `PX4-gazebo-models`
   submodule.

## Estimate

Phases 0 to 4: about 2 to 4 working days. Phase 2 is the largest.
