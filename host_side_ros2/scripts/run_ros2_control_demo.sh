#!/usr/bin/env bash
set -eo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

safe_source() {
  set +u
  # shellcheck disable=SC1090
  source "$1"
  set -u
}

safe_source /opt/ros/jazzy/setup.bash

if [[ ! -d "${ROOT_DIR}/.host_venv" ]]; then
  "${SCRIPT_DIR}/setup_host_env.sh"
fi

safe_source "${ROOT_DIR}/.host_venv/bin/activate"

if [[ ! -f "${ROOT_DIR}/install/setup.bash" ]]; then
  colcon build --base-paths "${ROOT_DIR}/zephyr_zenoh_bridge" "${ROOT_DIR}/zephyr_zenoh_hardware"
fi

safe_source "${ROOT_DIR}/install/setup.bash"
exec ros2 launch zephyr_zenoh_hardware demo.launch.py