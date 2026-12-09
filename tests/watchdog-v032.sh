#!/usr/bin/env bash
# Run only on a test host with a built/signed v0.3.2/v0.3.3/v0.3.4 module.
set -euo pipefail
module=$(realpath "${1:-./alx_it8617_probe.ko}")
base=/sys/kernel/alx_it8617_probe
[[ $EUID -eq 0 ]]
case "$(modinfo -F version "$module")" in 0.3.2|0.3.3|0.3.4) ;; *) exit 1 ;; esac
[[ "$(modinfo -F description "$module")" == "ALX IT8617 read-only diagnostics and isolated watchdog" ]]
[[ ! -d /sys/module/alx_it8617_probe ]]
loaded=0
cleanup() { if (( loaded )); then rmmod alx_it8617_probe; fi; }
trap cleanup EXIT
load() {
    insmod "$module" bench_only=1
    loaded=1
    assert mode=simulation_only
    assert hardware_writes=disabled
}
unload() { rmmod alx_it8617_probe; loaded=0; }
assert() { grep -Fxq -- "$1" "$base/snapshot" || { cat "$base/snapshot"; echo "FAIL: $1" >&2; exit 1; }; }
send() { printf '%s\n' "$*" > "$base/test"; }
reject() { if send "$@"; then echo "FAIL: accepted $*" >&2; exit 1; fi; }
start() { send "temp 45000"; send start_simulation; }
restored() {
    assert "result=$1"
    assert active=no
    assert restore=verified
    assert fault_latched=no
    assert sim_ctrl=0x90
    assert "sim_duty=${2:-0x50}"
    echo "PASS: $1"
}
latched() {
    assert "result=$1"
    assert active=no
    assert restore=failed
    assert fault_latched=yes
    send "temp 45000"
    reject start_simulation
    assert fault_latched=yes
    echo "PASS: $2"
    unload
    load
}

load
reject start_simulation
send "temp 58000"
reject start_simulation
echo "PASS: missing and hot sensor reject start"
start
for i in {1..10}; do send "temp 45000"; sleep 0.2; done
restored completed
start; sleep 1; restored heartbeat_timeout
start; send "temp 65000"; restored overtemperature
start; send sensor_error; restored sensor_error
start; send simulate_firmware_change; restored firmware_interference
start; send abort; restored manual_abort
start; send inject_read_error; restored backend_read_error
send "temp 45000"; send inject_read_error
reject start_simulation
assert result=start_read_error
assert active=no
assert fault_latched=no
echo "PASS: start read failure"
for kind in ctrl duty; do
    send "temp 45000"
    send "inject_start_${kind}_error"
    reject start_simulation
    restored start_write_error
done
send simulate_alternate_baseline
start; send abort
restored manual_abort 0x46
unload; load
for kind in ctrl duty read; do
    start
    send "inject_restore_${kind}_error"
    send abort
    latched manual_abort "restore $kind failure latches fault"
done
start
send simulate_bank_change
latched backend_read_error "bank change latches fault"
start; unload
echo "PASS: unload while active (inspect new kernel log for module_unload)"
dmesg | grep alx_it8617 | tail -n 25
echo "ALL SIMULATION CHECKS COMPLETED"
