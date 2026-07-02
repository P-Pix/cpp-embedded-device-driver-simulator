#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
SOCKET_PATH="/tmp/edds_device.sock"
SIM_LOG="/tmp/edds_demo_simulator.log"

cleanup() {
    if [[ -n "${SIM_PID:-}" ]] && kill -0 "${SIM_PID}" 2>/dev/null; then
        kill "${SIM_PID}" 2>/dev/null || true
        wait "${SIM_PID}" 2>/dev/null || true
    fi
    rm -f "${SOCKET_PATH}"
}
trap cleanup EXIT

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" -j2

rm -f "${SOCKET_PATH}" "${SIM_LOG}"
"${ROOT_DIR}/simulator/device_simulator.py" --socket "${SOCKET_PATH}" --verbose > "${SIM_LOG}" 2>&1 &
SIM_PID=$!

for _ in $(seq 1 50); do
    if [[ -S "${SOCKET_PATH}" ]]; then
        break
    fi
    sleep 0.1
done

if [[ ! -S "${SOCKET_PATH}" ]]; then
    echo "Simulator did not create ${SOCKET_PATH}" >&2
    cat "${SIM_LOG}" >&2 || true
    exit 1
fi

"${BUILD_DIR}/edds_cli" --socket "${SOCKET_PATH}" --command all --quiet
ctest --test-dir "${BUILD_DIR}" --output-on-failure

echo "Simulator log written to ${SIM_LOG}"
