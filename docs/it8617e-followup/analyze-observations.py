#!/usr/bin/env python3
"""Summarize a saved v0.3.4 hardware observation CSV without accessing sysfs."""

import argparse
import csv
import json
import math
from collections import Counter
from pathlib import Path


SPECIAL_COUNTS = (0, 0x0FFF, 0xFFFF)
HARDWARE_FIELDS = {
    "version": "0.3.4",
    "mode": "hardware_readonly",
    "hardware_writes": "disabled",
    "bench_enabled": "no",
    "snapshot_valid": "yes",
}


def bounds(values):
    return [min(values), max(values)] if values else None


def summarize_fan(rows, fan):
    counts = []
    speeds = []
    bad_samples = 0
    for row in rows:
        sample_valid = row[fan + "_sample_valid"]
        count = int(row[fan + "_count"])
        if sample_valid not in ("yes", "no") or not 0 <= count <= 0xFFFF:
            raise ValueError(f"{fan}: invalid sample record")
        usable_rpm = sample_valid == "yes" and count not in SPECIAL_COUNTS
        expected_flag = "yes" if usable_rpm else "no"
        rpm = row[fan + "_bios_rpm"]
        expected_rpm = str(675000 // count) if usable_rpm else ""
        if (row[fan + "_bios_rpm_valid"], rpm) != (expected_flag, expected_rpm):
            raise ValueError(f"{fan}: inconsistent BIOS RPM fields")
        if sample_valid == "no":
            bad_samples += 1
            continue
        counts.append(count)
        if usable_rpm:
            speeds.append(int(rpm))
    return {
        "count_range": bounds(counts),
        "distinct_counts": len(set(counts)),
        "bios_rpm_range": bounds(speeds),
        "invalid_samples": bad_samples,
        "special_counts": {f"0x{value:04X}": counts.count(value)
                           for value in SPECIAL_COUNTS},
    }


def analyze(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        header = reader.fieldnames or []
        if len(header) != len(set(header)):
            raise ValueError("CSV has duplicate columns")
        rows = list(reader)
    if not rows:
        raise ValueError("CSV has no sample rows")
    for row in rows:
        if None in row or None in row.values():
            raise ValueError("Inconsistent CSV row width")
        if any(row[key] != value for key, value in HARDWARE_FIELDS.items()):
            raise ValueError("Expected valid v0.3.4 hardware snapshots")
    elapsed = [float(row["elapsed_s"]) for row in rows]
    if any(not math.isfinite(value) or value < 0 for value in elapsed):
        raise ValueError("Expected finite nonnegative timestamps")
    if elapsed != sorted(elapsed):
        raise ValueError("Expected chronological CSV rows")
    registers = {}
    for key in ("bank_raw", "reg_4e"):
        values = [int(row[key], 16) for row in rows]
        if any(not 0 <= value <= 0xFF for value in values):
            raise ValueError(f"{key}: wanted an 8-bit register value")
        registers[key] = dict(sorted(Counter(f"0x{value:02X}" for value in values).items()))
    return {
        "samples": len(rows),
        "elapsed_seconds": bounds(elapsed),
        "tctl_mC": bounds([int(row["cpu_mC"]) for row in rows]),
        **registers,
        "profile_rows": dict(Counter(row["bios_profile"] for row in rows)),
        "curve_matches_bios_rows": sum(row["curve_matches_bios"] == "yes" for row in rows),
        "fan2": summarize_fan(rows, "fan2"),
        "fan3": summarize_fan(rows, "fan3"),
        "columns_present": {key: key in header
                            for key in ("reg_4f", "reg_82", "reg_83", "fan5_count")},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_file", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(analyze(args.csv_file), indent=2))
    except (OSError, KeyError, ValueError, csv.Error) as error:
        parser.exit(1, f"Cannot analyze CSV: {error}\n")


if __name__ == "__main__":
    main()
