#!/usr/bin/env python3
"""Offline screening of extracted firmware PE sections; no execution or hardware access.

A match is a candidate, not proof of port I/O. No match cannot exclude indirect I/O.
Pass an already extracted FFS directory; original firmware is not distributed here.
"""
import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path

PORTS = (0xA30, 0xA35, 0xA36)
MODULE = re.compile(r"smm|smi|thermal|hwm|fan", re.I)
LITERAL = re.compile(r"\b0xa3[056]\b", re.I)


def immediate_candidates(data):
    result = {}
    for port in PORTS:
        pattern = (rb"(?:\x66[\xb8-\xbf]" + port.to_bytes(2, "little")
                   + rb"|[\xb8-\xbf\x68]" + port.to_bytes(4, "little") + rb")")
        count = sum(1 for _ in re.finditer(pattern, data))
        if count:
            result[hex(port)] = count
    return result


def scan(directory):
    files = sorted(directory.glob("*.pe"))
    if not files:
        raise ValueError("No extracted *.pe files found")
    candidates = []
    selected = []
    for path in files:
        data = path.read_bytes()
        hits = immediate_candidates(data)
        if hits:
            candidates.append({"file": path.name, "sha256": hashlib.sha256(data).hexdigest(),
                               "immediate_candidates": hits})
        if MODULE.search(path.name.split("_")[0]):
            proc = subprocess.run(["objdump", "-d", "-Mintel", str(path.resolve())],
                                  capture_output=True, text=True, check=False)
            selected.append({"file": path.name, "returncode": proc.returncode,
                             "literal_matches": [line.strip() for line in proc.stdout.splitlines()
                                                 if LITERAL.search(line)]})
    return {"pe_files": len(files), "immediate_candidates": candidates,
            "selected_modules": selected,
            "disassembly_failures": sum(item["returncode"] != 0 for item in selected),
            "smm_excluded": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ffs_dir", type=Path)
    args = parser.parse_args()
    result = scan(args.ffs_dir)
    print(json.dumps(result, indent=2))
    return bool(result["disassembly_failures"])


if __name__ == "__main__":
    raise SystemExit(main())
