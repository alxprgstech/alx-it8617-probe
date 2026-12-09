#!/usr/bin/env bash
# Manual simulation-only test on supported HP 81B3, as root.
# Never use this script with v0.3.0 or a hardware backend.
set -euo pipefail

MODULE=${1:-./alx_it8617_probe.ko}
BASE=/sys/kernel/alx_it8617_probe
[[ $EUID -eq 0 ]] || { echo "Run as root"; exit 1; }
[[ "$(modinfo -F version "$MODULE")" == 0.3.1 ]] || { echo "Expected v0.3.1"; exit 1; }
[[ "$(modinfo -F description "$MODULE")" == "ALX IT8617 watchdog simulation" ]] || exit 1
[[ ! -d /sys/module/alx_it8617_probe ]] || { echo "Module already loaded"; exit 1; }

loaded=0
cleanup() { if (( loaded )); then rmmod alx_it8617_probe; fi; }
trap cleanup EXIT
insmod "$MODULE" bench_only=1
loaded=1
grep -qx 'mode=simulation_only' "$BASE/snapshot"
grep -qx 'hardware_writes=disabled' "$BASE/snapshot"

send() { printf '%s\n' "$*" > "$BASE/test"; }
start_test() { send "temp 45000"; send start_simulation; }
check_result() {
    local state
    state=$(cat "$BASE/snapshot")
    printf '%s\n' "$state"
    grep -qx "result=$1" <<<"$state"
    grep -qx "active=no" <<<"$state"
    grep -qx "sim_ctrl=0x90" <<<"$state"
    grep -qx "sim_duty=0x50" <<<"$state"
    echo "PASS: $1"
}

start_test
for i in {1..10}; do send "temp 45000"; sleep 0.2; done
check_result completed

start_test
sleep 1
check_result heartbeat_timeout

start_test
send "temp 65000"
check_result overtemperature

start_test
send sensor_error
check_result sensor_error

start_test
send simulate_firmware_change
sleep 0.3
check_result firmware_interference

start_test
send abort
check_result manual_abort

send "temp 58000"
if send start_simulation; then echo "FAIL: hot start accepted"; exit 1; fi
grep -qx 'active=no' "$BASE/snapshot"
echo "PASS: hot start rejected"

start_test
rmmod alx_it8617_probe
loaded=0
[[ ! -d /sys/module/alx_it8617_probe ]]
# Verify module_unload restoration in the new kernel log manually.
echo "PASS: unloaded; inspect new kernel log for module_unload"
dmesg | grep alx_it8617 | tail -n 25
