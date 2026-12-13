#!/usr/bin/env python3
"""Read-only observation of legacy hardware snapshots and k10temp.

Does not load modules, generate load, write sysfs, or change fan control.
Outputs CSV to stdout; errors and thermal stop messages go to stderr.
"""
import argparse
import csv
import sys
import time
from pathlib import Path

BASE = Path("/sys/kernel/alx_it8617_probe")
HWMON = Path("/sys/class/hwmon")
BASE_FIELDS = (
    "version", "mode", "hardware_writes", "bench_enabled",
    "snapshot_valid", "bank_raw", "bios_profile",
    "reg_0c", "reg_13", "reg_14", "reg_15", "reg_16",
    "reg_17", "reg_63", "reg_6b", "reg_73",
    "fan2_count", "fan2_sample_valid", "fan2_bios_rpm_valid", "fan2_bios_rpm",
    "fan3_count", "fan3_sample_valid", "fan3_bios_rpm_valid", "fan3_bios_rpm",
)

CURVE_REGS = tuple(range(0x68, 0x6f)) + tuple(range(0x70, 0x77))
CURVE_FIELDS = tuple(f"curve_{reg:02x}" for reg in CURVE_REGS)
EXTENDED_FIELDS = (
    "hardware_control", "control_blockers", "reg_4e",
    "curve_snapshot_valid", "curve_matches_bios",
) + CURVE_FIELDS
FIELDS = BASE_FIELDS + EXTENDED_FIELDS
PROFILES = (
    (0x00, 0x2a, 0x5a, 0x50, 0x28, 0x02, 0x0f,
     0x00, 0x2a, 0x5a, 0x46, 0x10, 0x02, 0x0f),
    (0x00, 0x2c, 0x4b, 0x6e, 0x95, 0x03, 0x0f,
     0x00, 0x2d, 0x46, 0x28, 0xbc, 0x02, 0x0f),
    (0x00, 0x2a, 0x5a, 0x91, 0x10, 0x02, 0x0f,
     0x00, 0x2a, 0x32, 0x84, 0x78, 0x02, 0x0f),
)


def validate_curve(values):
    if values.get("hardware_control") != "unavailable":
        raise ValueError("Hardware control must remain unavailable")
    if not values.get("control_blockers"):
        raise ValueError("Missing physical control blockers")
    marker = int(values.get("reg_4e", "-1"), 16)
    if not 0 <= marker <= 255:
        raise ValueError("Invalid 0x4e marker")
    flag = values.get("curve_snapshot_valid")
    match = values.get("curve_matches_bios")
    if flag not in ("yes", "no") or match not in ("yes", "no"):
        raise ValueError("Invalid curve flags")
    if flag == "no":
        if match != "no" or any(k in values for k in CURVE_FIELDS):
            raise ValueError("Unstable curve must not contain data")
        return
    if any(k not in values for k in CURVE_FIELDS):
        raise ValueError("Incomplete raw curve")
    raw = tuple(int(values[k], 16) for k in CURVE_FIELDS)
    if any(not 0 <= v <= 255 for v in raw):
        raise ValueError("Invalid curve byte")
    if raw[3] != int(values["reg_6b"], 16) or raw[10] != int(values["reg_73"], 16):
        raise ValueError("Curve disagrees with base snapshot")
    profile = int(values["bios_profile"])
    if not 0 <= profile <= len(PROFILES):
        raise ValueError("Invalid profile number")
    actual_match = bool(profile and raw == PROFILES[profile - 1])
    if match != ("yes" if actual_match else "no"):
        raise ValueError("Inconsistent BIOS curve comparison")


def parse_snapshot(text):
    values = {}
    for line in text.splitlines():
        key, sep, value = line.partition("=")
        if not sep or not key or key in values:
            raise ValueError("Malformed snapshot")
        values[key] = value
    expected = {
        "mode": "hardware_readonly",
        "hardware_writes": "disabled", "bench_enabled": "no",
    }
    if values.get("version") not in ("0.3.3", "0.3.4", "0.4.0") or any(
            values.get(k) != v for k, v in expected.items()):
        raise ValueError("Expected a supported read-only hardware mode")
    if values.get("snapshot_valid") != "yes":
        raise ValueError("Controller snapshot is not valid")
    if values.get("bank_raw") is None or int(values["bank_raw"], 16) & 0x60:
        raise ValueError("Unexpected bank candidate")
    for field in BASE_FIELDS:
        if field.endswith("_bios_rpm"):
            continue
        if field not in values:
            raise ValueError("Missing field: " + field)
    for fan in ("fan2", "fan3"):
        count = int(values[fan + "_count"])
        sample = values[fan + "_sample_valid"]
        flag = values[fan + "_bios_rpm_valid"]
        if not 0 <= count <= 65535 or sample not in ("yes", "no"):
            raise ValueError("Invalid tach sample")
        valid = sample == "yes" and count not in (0, 0x0fff, 0xffff)
        if flag != ("yes" if valid else "no"):
            raise ValueError("Invalid tach validity flag")
        if valid and values.get(fan + "_bios_rpm") != str(675000 // count):
            raise ValueError("Unexpected BIOS RPM result")
        if not valid and fan + "_bios_rpm" in values:
            raise ValueError("Unexpected RPM for invalid count")
    if values['version'] in ('0.3.4', '0.4.0'):
        validate_curve(values)
    return values


def find_sensor():
    paths = [p / "temp1_input" for p in HWMON.glob("hwmon*")
             if (p / "name").read_text().strip() == "k10temp"]
    if len(paths) != 1:
        raise RuntimeError("Cannot uniquely identify k10temp")
    return paths[0]


def observe(samples, interval, label):
    if (BASE / "test").exists():
        raise RuntimeError("Simulation/control interface is present")
    sensor = find_sensor()
    writer = csv.DictWriter(sys.stdout, fieldnames=("elapsed_s", "cpu_mC", "noise_label") + FIELDS,
                            extrasaction="ignore")
    writer.writeheader()
    start = time.monotonic()
    for i in range(samples):
        temp = int(sensor.read_text().strip())
        if not 0 <= temp < 60000:
            raise RuntimeError("Temperature outside observation range; stopping")
        values = parse_snapshot((BASE / "snapshot").read_text())
        writer.writerow(dict(values, elapsed_s=f"{time.monotonic()-start:.3f}", cpu_mC=temp, noise_label=label))
        sys.stdout.flush()
        if i + 1 < samples:
            time.sleep(interval)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--samples", type=int, default=10, choices=range(1, 61),
                        metavar="1..60")
    parser.add_argument("--interval", type=float, default=1.0, metavar="1..10")
    parser.add_argument("--label", choices=("quiet", "noisy", "unknown"), default="unknown",
                        help="Operator-observed noise label, not a sensor measurement")
    args = parser.parse_args()
    if not 1 <= args.interval <= 10:
        parser.error("interval must be 1..10 seconds")
    try:
        observe(args.samples, args.interval, args.label)
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"Observation stopped: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
