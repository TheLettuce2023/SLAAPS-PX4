#!/usr/bin/env python3
"""Scripted SLAAPS flight-path test in Gazebo SITL (docs/SLAAPS_GZ_SITL_PLAN.md, Phase 6).

Runs in WSL from the checkout: starts the air-start world headless with the board files, the launch profile and the
SITL overlay (scripts/sitl/run_slaaps_gz.sh), applies the stabilized-manual profile, enters SLAAPS Manual, arms on the
post, sets the throttle, releases the vehicle and flies a fixed stick profile as a pinned MAVLink pilot. Then it
reads the flight log and checks that SLAAPS stayed engaged, the vehicle kept height and each stick input moved it the
commanded way. Exit status 0 when every check passes.

    python3 scripts/sitl/slaaps_flight_path_test.py [--build DIR] [--keep] [--log FILE]

QGroundControl may stay connected, but with its joystick input off: PX4 keeps the first MAVLink stick source, so a
QGC joystick would win over this test's input. --log FILE checks an existing log only.
Needs pymavlink, pyulog and numpy.
"""

import argparse
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import threading
import time

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
LAUNCHER = ROOT / 'scripts/sitl/run_slaaps_gz.sh'
PARAMS = ROOT / 'Tools/slaaps/parameters'
PROFILE_FILES = ['slaaps_vehicle.params', 'slaaps_canard_trims.params', 'slaaps_outputs.params', 'slaaps_launch.params',
                 'slaaps_sitl.params']
RUN_DIR = Path.home() / '.cache/slaaps-px4/slaaps-gz'
CONSOLE = Path.home() / '.cache/slaaps-px4/flight_path_test.log'
SENDER_SYSTEM = 245  # the test's own pilot identity; SLAAPS is pinned to it for the test
LOGGED_TOPICS = ['vehicle_attitude', 'vehicle_angular_velocity', 'manual_control_setpoint', 'vehicle_status',
                 'vehicle_local_position', 'vehicle_local_position_groundtruth', 'vehicle_attitude_groundtruth',
                 'slaaps_status', 'slaaps_manual_command', 'airspeed', 'battery_status']

# Stick profile after release, as (start s, roll, pitch, yaw, throttle) in PX4's -1..1 stick convention. Pitch is the
# forward stick, so negative pitch is nose-up. Throttle -1..1 maps to 0..100% EDF. The vehicle has no wing: it holds
# height only nose-up on its thrust, and centred sticks hold the attitude they were released at, so the profile climbs
# at full thrust and banks briefly. Inputs start 3 s after release, once SLAAPS has caught the roll the EDF torque puts
# in at release (about -90 deg within 1 s at full thrust).
PROFILE = [
    (0.0, 0.0, 0.0, 0.0, 1.0),  # leave the post at full thrust, hands off
    (3.0, 0.0, -0.5, 0.0, 1.0),  # pitch up to a climb attitude
    (5.5, 0.0, 0.0, 0.0, 1.0),  # hands off: hold it
    (8.0, 0.3, 0.0, 0.0, 1.0),  # roll right
    (9.5, 0.0, 0.0, 0.0, 1.0),  # hands off
    (12.0, -0.3, 0.0, 0.0, 1.0),  # roll left
    (13.5, 0.0, 0.0, 0.0, 1.0),  # hands off
]
FLIGHT_S = 16.0

# Pass criteria (test design values, not vehicle requirements).
MIN_HEIGHT_M = 20.0
MIN_PITCH_UP_DEG = 5.0  # pitch rise over the pitch-up input
MIN_ROLL_DEG = 10.0  # roll change over each roll input, in the commanded direction
MAX_SETTLE_RATE = 0.5  # rad/s, body rates at the end of each hands-off segment


class Pilot:
    """MANUAL_CONTROL and a GCS heartbeat at 25 Hz from the test's own system ID; sticks follow set()."""

    def __init__(self):
        from pymavlink import mavutil
        self._mav = mavutil.mavlink_connection('udpout:127.0.0.1:18570', source_system=SENDER_SYSTEM,
                                               source_component=190)
        self._sticks = (0.0, 0.0, 0.0, -1.0)
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()

    def set(self, roll, pitch, yaw, throttle):
        self._sticks = (roll, pitch, yaw, throttle)

    def _run(self):
        from pymavlink import mavutil
        last_heartbeat = 0.0
        while not self._stop.is_set():
            now = time.monotonic()
            if now - last_heartbeat >= 1.0:
                self._mav.mav.heartbeat_send(mavutil.mavlink.MAV_TYPE_GCS, mavutil.mavlink.MAV_AUTOPILOT_INVALID, 0, 0, 0)
                last_heartbeat = now
            roll, pitch, yaw, throttle = self._sticks
            self._mav.mav.manual_control_send(1, int(round(pitch * 1000)), int(round(roll * 1000)),
                                              int(round((throttle + 1) * 500)), int(round(yaw * 1000)), 0)
            time.sleep(0.04)

    def stop(self):
        self._stop.set()
        self._thread.join(timeout=2)


def px4(build, *args, check=False):
    result = subprocess.run([str(build / 'bin' / f'px4-{args[0]}'), *args[1:]], cwd=RUN_DIR, capture_output=True,
                            text=True, timeout=30)
    if check and result.returncode:
        raise RuntimeError(f'px4-{args[0]} failed: {result.stdout}{result.stderr}')
    return result.stdout + result.stderr


def slaaps_value(build, key):
    match = re.search(rf'{key}=(-?\d+)', px4(build, 'slaaps', 'status'))
    return int(match.group(1)) if match else None


def stop_simulation():
    subprocess.run(['pkill', '-x', 'px4'], check=False)
    subprocess.run(['pkill', '-f', '[g]z sim'], check=False)
    time.sleep(2)


def fly(build_arg):
    stop_simulation()
    command = [str(LAUNCHER), '--headless', '--daemon', '--clean']
    if build_arg:
        command += ['--build', build_arg]
    for name in PROFILE_FILES:
        command += ['--params', str(PARAMS / name)]
    console = CONSOLE.open('w')
    launcher = subprocess.Popen(command, stdout=console, stderr=subprocess.STDOUT, start_new_session=True)
    deadline = time.monotonic() + 180
    build = None
    while time.monotonic() < deadline:
        text = CONSOLE.read_text(errors='replace')
        match = re.search(r'PX4 build: (\S+)', text)
        if match:
            build = Path(match.group(1))
        if 'Startup script returned' in text:
            break
        if launcher.poll() is not None:
            raise RuntimeError(f'the launcher exited early; see {CONSOLE}')
        time.sleep(1)
    else:
        raise RuntimeError(f'PX4 did not finish starting; see {CONSOLE}')
    time.sleep(15)  # estimator alignment and the first bank reports

    pilot = Pilot()
    try:
        px4(build, 'param', 'set', 'SLA_IN_SYS', str(SENDER_SYSTEM), check=True)
        px4(build, 'param', 'set', 'SLA_CFG_KIND', '1', check=True)
        time.sleep(3)  # the scope must take effect before the apply counter moves
        px4(build, 'param', 'set', 'SLA_CFG_APPLY', '1', check=True)
        time.sleep(4)
        if slaaps_value(build, 'configuration valid') != 1:
            raise RuntimeError('SLAAPS did not accept the profile: ' + px4(build, 'slaaps', 'status'))
        px4(build, 'commander', 'mode', 'ext1')
        time.sleep(4)
        if slaaps_value(build, 'manual entry') != 8:
            raise RuntimeError('SLAAPS Manual is not prepared (manual entry ' + str(slaaps_value(build, 'manual entry'))
                               + '); is a QGroundControl joystick sending input?')

        logging_dir = RUN_DIR / 'fs/etc/logging'
        logging_dir.mkdir(parents=True, exist_ok=True)
        (logging_dir / 'logger_topics.txt').write_text(''.join(f'{topic} 0 0\n' for topic in LOGGED_TOPICS))
        px4(build, 'logger', 'stop')
        time.sleep(1)
        px4(build, 'logger', 'start', '-b', '4000', '-t')
        time.sleep(1)
        px4(build, 'logger', 'on')
        time.sleep(1)

        px4(build, 'commander', 'arm', check=True)
        time.sleep(2)
        pilot.set(0.0, 0.0, 0.0, 1.0)  # spin up on the post
        time.sleep(1.5)
        subprocess.run([str(LAUNCHER), 'release'], check=True, capture_output=True)
        release = time.monotonic()
        for index, (start, roll, pitch, yaw, throttle) in enumerate(PROFILE):
            end = PROFILE[index + 1][0] if index + 1 < len(PROFILE) else FLIGHT_S
            while time.monotonic() - release < start:
                time.sleep(0.01)
            pilot.set(roll, pitch, yaw, throttle)
            while time.monotonic() - release < end:
                time.sleep(0.01)
        px4(build, 'logger', 'off')
        time.sleep(1)
        px4(build, 'commander', 'disarm', '-f')
    finally:
        pilot.stop()
    logs = sorted((RUN_DIR / 'fs/log').glob('*/*.ulg'), key=os.path.getmtime)
    return logs[-1]


def check(log_path):
    from pyulog import ULog
    log = ULog(str(log_path), LOGGED_TOPICS)
    topics = {m.name: m.data for m in log.data_list if m.multi_id == 0}
    gt, att = topics['vehicle_local_position_groundtruth'], topics['vehicle_attitude_groundtruth']
    av, sticks, status = topics['vehicle_angular_velocity'], topics['manual_control_setpoint'], topics['slaaps_status']

    def series(data, key):
        return data['timestamp'].astype(float), data[key].astype(float)

    def value(data, key, t):
        ts, ys = series(data, key)
        return float(np.interp(t, ts, ys))

    def euler(t):
        w, x, y, z = (value(att, f'q[{k}]', t) for k in range(4))
        roll = math.degrees(math.atan2(2 * (w * x + y * z), 1 - 2 * (x * x + y * y)))
        pitch = math.degrees(math.asin(max(-1.0, min(1.0, 2 * (w * y - z * x)))))
        return roll, pitch

    speed = np.hypot(gt['vx'], gt['vy'])
    moving = np.nonzero(speed > 5)[0]
    if not len(moving):
        return [('release', False, 'the vehicle never left the post')]
    release = float(gt['timestamp'][moving[0]])
    end = release + FLIGHT_S * 1e6

    # Segment boundaries from the stick values PX4 actually received (sim time), matched to the profile in order.
    ts, roll_in = series(sticks, 'roll')
    _, pitch_in = series(sticks, 'pitch')

    def first(mask, after):
        index = np.nonzero(mask & (ts > after))[0]
        return float(ts[index[0]]) if len(index) else None

    pitch_up = first(pitch_in < -0.2, release)
    pitch_up_end = first(np.abs(pitch_in) < 0.05, pitch_up) if pitch_up else None
    roll_right = first(roll_in > 0.2, pitch_up_end or release)
    roll_right_end = first(np.abs(roll_in) < 0.05, roll_right) if roll_right else None
    roll_left = first(roll_in < -0.2, roll_right_end or release)
    roll_left_end = first(np.abs(roll_in) < 0.05, roll_left) if roll_left else None

    results = []
    st_t, entry = series(status, 'manual_entry_status')
    flying = (st_t >= release) & (st_t <= end)
    engaged = bool(np.all(entry[flying] == 12)) if flying.any() else False
    results.append(('SLAAPS engaged for the whole flight', engaged,
                    'manual entry running throughout' if engaged else
                    f'left Manual {(float(st_t[flying][entry[flying] != 12][0]) - release) / 1e6:.1f} s after release'))
    _, z = series(gt, 'z')
    window = (gt['timestamp'] >= release) & (gt['timestamp'] <= end)
    lowest = float(-z[window].max())
    results.append((f'height stays above {MIN_HEIGHT_M:.0f} m', lowest > MIN_HEIGHT_M, f'lowest {lowest:.1f} m'))

    def change(start, stop, pick):
        return pick(euler(stop)) - pick(euler(start))

    if pitch_up and pitch_up_end:
        rise = change(pitch_up, pitch_up_end, lambda e: e[1])
        results.append(('pitch-up input raises the nose', rise > MIN_PITCH_UP_DEG, f'pitch {rise:+.1f} deg'))
    else:
        results.append(('pitch-up input raises the nose', False, 'pitch-up input not found in the log'))
    for name, start, stop, sign in [('roll-right input rolls right', roll_right, roll_right_end, 1),
                                    ('roll-left input rolls left', roll_left, roll_left_end, -1)]:
        if start and stop:
            delta = change(start, stop, lambda e: e[0])
            results.append((name, sign * delta > MIN_ROLL_DEG, f'roll {delta:+.1f} deg'))
        else:
            results.append((name, False, 'input not found in the log'))

    settle_points = [t for t in (pitch_up, roll_right, roll_left, end) if t]
    for t in settle_points:
        p, q = abs(value(av, 'xyz[0]', t - 0.2e6)), abs(value(av, 'xyz[1]', t - 0.2e6))
        label = f'settled hands-off before {(t - release) / 1e6:.1f} s'
        results.append((label, max(p, q) < MAX_SETTLE_RATE, f'roll rate {p:.2f}, pitch rate {q:.2f} rad/s'))

    print(f'log {log_path}; release at {release / 1e6:.2f} s')
    print('  t(s)  height  speed   roll  pitch | sticks roll pitch throttle')
    for k in range(0, int(FLIGHT_S) + 1):
        t = release + k * 1e6
        r, pch = euler(t)
        print(f'{k:6d} {-value(gt, "z", t):7.1f} {math.hypot(value(gt, "vx", t), value(gt, "vy", t)):6.1f} '
              f'{r:6.1f} {pch:6.1f} | {value(sticks, "roll", t):+.2f} {value(sticks, "pitch", t):+.2f} '
              f'{value(sticks, "throttle", t):+.2f}')
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--build', help='px4_sitl_slaaps build directory (default: the launcher picks the newest)')
    parser.add_argument('--keep', action='store_true', help='leave the simulation running afterwards')
    parser.add_argument('--log', type=Path, help='check this log only, without flying')
    args = parser.parse_args()
    try:
        log_path = args.log or fly(args.build)
    finally:
        if not args.log and not args.keep:
            stop_simulation()
    results = check(log_path)
    width = max(len(name) for name, _, _ in results)
    for name, passed, detail in results:
        print(f'{"PASS" if passed else "FAIL"}  {name:{width}s}  {detail}')
    passed = all(ok for _, ok, _ in results)
    print('RESULT', 'PASS' if passed else 'FAIL')
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
