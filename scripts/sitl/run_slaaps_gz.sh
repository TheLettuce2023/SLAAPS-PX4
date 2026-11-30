#!/usr/bin/env bash
#
# SLAAPS Gazebo SITL (docs/SLAAPS_GZ_SITL_PLAN.md, Phase 3).
#
# Starts the air-start world (worlds/slaaps_launch.sdf) with the SLAAPS model (models/slaaps_uav), then PX4 on
# airframe 22001_gz_slaaps, attached to that model. No sudo: it runs a px4_sitl_slaaps build made by
#   python3 Tools/slaaps/build_native.py
# (the newest one in /var/tmp, unless --build is given).
#
# Usage:
#   scripts/sitl/run_slaaps_gz.sh [options]   start Gazebo and PX4; the PX4 shell runs in this terminal
#   scripts/sitl/run_slaaps_gz.sh release     release the held vehicle (from another terminal)
#
# Options:
#   --build DIR      px4_sitl_slaaps build directory (contains bin/px4)
#   --params FILE    QGC parameter file applied at every start, after the airframe; repeat it, later files win
#   --headless       no Gazebo window
#   --clean          start from default parameters (new run directory)
#   --daemon         run PX4 without its shell (for scripts; stop it with px4-shutdown or by killing px4)
#
# Under WSL the Gazebo window renders on the GPU (Mesa's D3D12 driver, NVIDIA card preferred); SLAAPS_GZ_CPU=1 keeps
# Mesa's CPU renderer.
#
# Flow: start, connect QGroundControl to UDP <WSL address>:18570, wait until PX4 is ready, select SLAAPS Manual and
# arm (captive stage), then release. The vehicle leaves at about 20 m/s, 50 m above the ground.

set -euo pipefail

world=slaaps_launch
release_topic=/slaaps/air_start/release

if [[ "${1:-}" == release ]]; then
	exec gz topic -t "$release_topic" -m gz.msgs.Empty -p ""
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cache_root="${SLAAPS_PX4_CACHE_DIR:-$HOME/.cache/slaaps-px4}"
build="${SLAAPS_PX4_BUILD:-}"
params=()
headless="${HEADLESS:-}"
clean=0
daemon=()

while [[ $# -gt 0 ]]; do
	case "$1" in
	--build) build="$2"; shift 2 ;;
	--params) params+=("$(realpath "$2")"); shift 2 ;;
	--headless) headless=1; shift ;;
	--clean) clean=1; shift ;;
	--daemon) daemon=(-d); shift ;;
	-h | --help) sed -n '2,24p' "${BASH_SOURCE[0]}"; exit 0 ;;
	*) printf 'Unknown option: %s (see --help)\n' "$1" >&2; exit 2 ;;
	esac
done

# The newest sealed px4_sitl_slaaps build from build_native.py; test builds are skipped.
if [[ -z "$build" ]]; then
	while read -r dir; do
		if [[ -f "$dir/result.json" && -x "$dir/build/bin/px4" ]] \
			&& ! grep -q 'px4_sitl_slaaps-test' "$dir/source-manifest.json" 2>/dev/null; then
			build="$dir/build"
			break
		fi
	done < <(find /var/tmp -maxdepth 1 -type d -name 'slaaps-native-*' -printf '%T@ %p\n' 2> /dev/null | sort -rn | cut -d' ' -f2-)
fi

if [[ -z "$build" || ! -x "$build/bin/px4" ]]; then
	printf 'ERROR: no px4_sitl_slaaps build found. Build one (no sudo, about 5 minutes):\n' >&2
	printf '  python3 Tools/slaaps/build_native.py\n' >&2
	exit 1
fi

if [[ ! -f "$build/src/modules/simulation/gz_plugins/libAirStartPlugin.so" ]]; then
	printf 'ERROR: %s has no air-start plugin; rebuild with Tools/slaaps/build_native.py\n' "$build" >&2
	exit 1
fi

if ! command -v gz > /dev/null; then
	printf 'ERROR: Gazebo (gz sim, Harmonic) is not installed in this environment\n' >&2
	exit 1
fi

# PX4's startup scripts split paths on spaces, so reach the checkout through a space-free link.
src_root="$repo_root"

if [[ "$src_root" == *" "* ]]; then
	mkdir -p "$cache_root"

	if [[ -e "$cache_root/src" && ! -L "$cache_root/src" ]]; then
		printf 'ERROR: %s exists and is not a link; move it away\n' "$cache_root/src" >&2
		exit 1
	fi

	ln -sfn "$repo_root" "$cache_root/src"
	src_root="$cache_root/src"
fi

run_dir="$cache_root/slaaps-gz"

if ((clean)); then
	rm -rf "$run_dir"
fi

mkdir -p "$run_dir"

# The build's Gazebo paths (stock models, PX4 plugins, server.config), plus the project's model and world.
set +u
# shellcheck disable=SC1091
source "$build/rootfs/gz_env.sh"
set -u
export GZ_SIM_RESOURCE_PATH="$src_root/models:$src_root/worlds:$GZ_SIM_RESOURCE_PATH"

# Render on the GPU under WSL. Without a selection Mesa falls back to its CPU renderer (llvmpipe), even though WSL
# provides a GPU (/dev/dxg) through Mesa's D3D12 driver. The NVIDIA card is preferred because a laptop may also have
# an integrated GPU; a name that matches no adapter leaves Mesa's default adapter. SLAAPS_GZ_CPU=1 keeps the CPU
# renderer, and values already set in the environment win.
if [[ -z "${SLAAPS_GZ_CPU:-}" && -e /dev/dxg ]]; then
	export GALLIUM_DRIVER="${GALLIUM_DRIVER:-d3d12}"
	export MESA_D3D12_DEFAULT_ADAPTER_NAME="${MESA_D3D12_DEFAULT_ADAPTER_NAME:-NVIDIA}"
fi

# Parameter files apply at every start, after the airframe, in the order given.
for file in "${params[@]}"; do
	while IFS=$'\t' read -r _ _ name value _; do
		if [[ "$name" =~ ^[A-Z][A-Z0-9_]*$ && -n "$value" ]]; then
			export "PX4_PARAM_$name=$value"
		fi
	done < <(grep -v '^#' "$file" | tr -d '\r')
done

gz_pids=()

stop_gazebo() {
	for pid in "${gz_pids[@]}"; do
		kill -- "-$pid" 2> /dev/null || true
	done
}

trap stop_gazebo EXIT

if gz topic -l 2> /dev/null | grep -q "^/world/$world/clock"; then
	printf 'Gazebo already runs world %s; PX4 attaches to it.\n' "$world"
else
	setsid gz sim --verbose="${GZ_VERBOSE:-1}" -r -s "$src_root/worlds/$world.sdf" &
	gz_pids+=("$!")

	if [[ -z "$headless" ]]; then
		setsid gz sim -g > /dev/null 2>&1 &
		gz_pids+=("$!")
	fi
fi

wsl_ip="$(hostname -I 2> /dev/null | awk '{print $1}')"
printf 'PX4 build: %s\n' "$build"
printf 'QGroundControl: UDP %s:18570\n' "${wsl_ip:-<WSL address>}"
printf 'Release the vehicle with: %q release\n' "$repo_root/scripts/sitl/run_slaaps_gz.sh"

cd "$run_dir"
export PX4_SIM_MODEL=gz_slaaps PX4_GZ_WORLD="$world"
"$build/bin/px4" "${daemon[@]}" -w "$run_dir" "$build/etc"
