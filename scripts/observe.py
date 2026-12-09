#!/usr/bin/env python3
"""Read-only observation of v0.3.3 hardware snapshots and k10temp.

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
FIELDS = (
    "version", "mode", "hardware_writes", "bench_enabled",
    "snapshot_valid", "bank_raw", "bios_profile",
    "reg_0c", "reg_13", "reg_14", "reg_15", "reg_16",
    "reg_17", "reg_63", "reg_6b", "reg_73",
    "fan2_count", "fan2_sample_valid", "fan2_bios_rpm_valid", "fan2_bios_rpm",
    "fan3_count", "fan3_sample_valid", "fan3_bios_rpm_valid", "fan3_bios_rpm",
)


def parse_snapshot(text):
    values = {}
    for line in text.splitlines():
        key, sep, value = line.partition("=")
        if not sep or not key or key in values:
            raise ValueError("Malformed snapshot")
        values[key] = value
    expected = {
        "version": "0.3.3", "mode": "hardware_readonly",
        "hardware_writes": "disabled", "bench_enabled": "no",
    }
    if any(values.get(k) != v for k, v in expected.items()):
        raise ValueError("Expected v0.3.3 read-only hardware mode")
    if values.get("snapshot_valid") != "yes":
        raise ValueError("Controller snapshot is not valid")
    if values.get("bank_raw") is None or int(values["bank_raw"], 16) & 0x60:
        raise ValueError("Unexpected bank candidate")
    for field in FIELDS:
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
    return values


def find_sensor():
    paths = [p / "temp1_input" for p in HWMON.glob("hwmon*")
             if (p / "name").read_text().strip() == "k10temp"]
    if len(paths) != 1:
        raise RuntimeError("Cannot uniquely identify k10temp")
    return paths[0]


def observe(samples, interval):
    if (BASE / "test").exists():
        raise RuntimeError("Simulation/control interface is present")
    sensor = find_sensor()
    writer = csv.DictWriter(sys.stdout, fieldnames=("elapsed_s", "cpu_mC") + FIELDS,
                            extrasaction="ignore")
    writer.writeheader()
    start = time.monotonic()
    for i in range(samples):
        temp = int(sensor.read_text().strip())
        if not 0 <= temp < 60000:
            raise RuntimeError("Temperature outside observation range; stopping")
        values = parse_snapshot((BASE / "snapshot").read_text())
        writer.writerow(dict(values, elapsed_s=f"{time.monotonic()-start:.3f}", cpu_mC=temp))
        sys.stdout.flush()
        if i + 1 < samples:
            time.sleep(interval)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--samples", type=int, default=10, choices=range(1, 61),
                        metavar="1..60")
    parser.add_argument("--interval", type=float, default=1.0, metavar="1..10")
    args = parser.parse_args()
    if not 1 <= args.interval <= 10:
        parser.error("interval must be 1..10 seconds")
    try:
        observe(args.samples, args.interval)
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"Observation stopped: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
