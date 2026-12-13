import csv
import hashlib
import importlib.machinery
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "scripts"
sys.path.insert(0, str(SCRIPTS))
loader = importlib.machinery.SourceFileLoader("it8617diag", str(SCRIPTS / "it8617-diag"))
spec = importlib.util.spec_from_loader(loader.name, loader)
diag = importlib.util.module_from_spec(spec)
loader.exec_module(diag)
sys.path.pop(0)


def fixture(count, i=1, **overrides):
    """Synthetic bank-zero sample with all sensor and profile bytes present."""
    high, low = divmod(count, 256)
    sample = dict(kind="synthetic", bios="F.21", board="HP Iris-A8", ssid="81B3",
                  kernel="6.12.121+deb13-amd64", module=diag.VERSION,
                  chip_id="0x8617", utc="2026-12-13T10:00:00+00:00")
    sample["diagnostic"] = dict(
        context="consistent", bank_before=0, bank_after=0, marker_before=63, marker_after=63,
        profile_stable=True, curve_stable=True, started_ns=i * 10**9, ended_ns=i * 10**9 + 1,
        tach={str(fan): dict(status="stable", attempts=[[high, low, high, low, high]])
              for fan in diag.FANS},
        registers={f"{reg:02x}": value for reg, value in zip(diag.PROFILE_REGS, diag.BIOS_PROFILES[0])}
        | {f"{reg:02x}": i for reg in diag.TEMPS + diag.VOLTS},
        curve={f"{reg:02x}": value for reg, value in zip(diag.CURVE_REGS, diag.PROFILES[0])},
    )
    sample["diagnostic"].update(overrides)
    return diag.snapshot(sample)


class DiagnosticTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.path = Path(work.name)

    def series(self, counts, **fields):
        path = self.path / "series.jsonl"
        path.write_text("".join(json.dumps(fixture(count, i, **fields)) + "\n"
                                for i, count in enumerate(counts, 1)), encoding="utf-8")
        return path

    def test_decoding_zero_fff_ffff_large_and_truncation(self):
        for raw, overview, direct, post in (
            (0, None, None, "error_compare_no_match"),
            (0x0FFF, 164, None, "error_compare_match"),
            (0xFFFF, None, None, "error_compare_match"),
            (0x1234, 144, 144, "error_compare_no_match"),
            (1, 675000 & 0xFFFF, 675000, "error_compare_no_match"),
        ):
            with self.subTest(raw=raw):
                row = fixture(raw)
                self.assertEqual(row["fans"]["2"]["raw_count"], raw)
                self.assertEqual(row["fans"]["2"]["bios_overview_rpm_u16"], overview)
                self.assertEqual(row["fans"]["2"]["bios_direct_rpm"], direct)
                self.assertEqual(row["fans"]["2"]["oemdxe_post"], post)
                self.assertEqual(row["fans"]["5"]["arithmetic_rpm"], 675000 // raw if raw else None)
                self.assertEqual(row["fans"]["5"]["oemdxe_post"], "not_attested")
                self.assertEqual(row["fans"]["5"]["above_0x0fff"], raw > 0x0FFF)

    def test_clean_samples_changing_constant_and_special_values(self):
        for counts, expected in (
            ([400, 500, 300], "partial_support"),
            ([330, 330, 330], "inconclusive"),
            ([0x0FFF] * 3, "inconclusive"),
            ([0xFFFF] * 3, "inconclusive"),
            ([0x1234, 0x1234, 0x4321], "partial_support"),
        ):
            with self.subTest(counts=counts):
                result = diag.analyze(self.series(counts))
                self.assertEqual(result["jerome"]["status"], expected)
                self.assertEqual(result["jerome"]["independent_samples"], 0)
                self.assertIsNone(result["jerome"]["physical_header"])
                self.assertEqual(result["metrics"]["fan5_raw"]["max"], max(counts))
                self.assertEqual(result["provenance"], {"synthetic": 3})

    def test_unstable_low_high_and_missing(self):
        for values in ([1, 2, 1, 3, 1], [1, 2, 2, 2, 1], [1, 2, 1, 2, 3]):
            row = fixture(2, tach={"5": {"status": "stable", "attempts": [values]}})
            self.assertEqual(row["fans"]["5"]["status"], "unstable")
            self.assertEqual(row["fans"]["5"]["raw_count"], 0x102)
            self.assertEqual(row["fans"]["2"]["status"], "unavailable")

    def test_marker_and_bank_change_with_partial_rows(self):
        for fields, reason in (({"marker_after": 47}, "marker_changed"),
                               ({"bank_after": 32}, "bank_changed")):
            path = self.series([444, 555], **fields)
            result = diag.analyze(path)
            self.assertEqual(result["contexts"], {reason: 2})
            self.assertEqual(result["jerome"]["status"], "insufficient")
            self.assertEqual(result["partial_samples"], 2)

    def test_unavailable_interface_and_unsupported_schema(self):
        live = diag.Live(self.path / "missing", self.path, self.path)
        row = live.capture()
        self.assertIn("interface_missing", row["errors"])
        self.assertEqual(row["fans"]["5"]["status"], "unavailable")
        with self.assertRaises(ValueError):
            diag.snapshot({"schema": 2})
        with self.assertRaises(ValueError):
            diag.decode_probe("schema=2\nmode=hardware_readonly")

    def test_invalid_fan_status_and_raw_probe_order(self):
        kernel = """schema=1
version=0.4.0
source_sha256=unavailable
mode=hardware_readonly
started_ns=5
ended_ns=6
context=consistent
bank_before=0x00
bank_after=0x00
reg_4f_status=excluded_unverified
profile_stable=1
curve_stable=1
marker_before=0x3f
marker_after=0x3f
fan2_status=unavailable
fan3_status=unavailable
fan5_status=stable
fan5_try1=ab,cd,ab,cd,ab
"""
        _, _, data = diag.decode_probe(kernel)
        row = diag.snapshot({"diagnostic": data})
        self.assertEqual(row["fans"]["5"]["raw_count"], 0xABCD)
        bad = kernel.replace("fan5_status=stable", "fan5_status=unknown")
        with self.assertRaises(ValueError):
            diag.decode_probe(bad)

    def test_historical_profile_and_comparison(self):
        history = ROOT / diag.FOLLOWUP / diag.HISTORY
        old = diag.analyze(history)
        self.assertEqual(old["samples"], 10)
        self.assertEqual(old["error_samples"], 0)
        self.assertEqual(old["metrics"]["fan2_raw"]["min"], 228)
        self.assertEqual(old["metrics"]["fan3_raw"]["max"], 308)
        self.assertEqual(old["fan_statuses"]["5"], {"unavailable": 10})
        path = self.series([301, 302])
        diff = diag.compare(path, history)
        self.assertIn("fan5_raw", diff["changed_metrics"])
        self.assertEqual(diag.compare(path, profile=1)["1"]["73"]["expected"], 0x46)

    def test_evidence_threshold_uses_independent_rpm_and_attestation(self):
        counts = [300, 400, 500]
        self.series(counts)
        marks = self.path / "marks.jsonl"
        values = [dict(sample=i, header="CFAN", source="optical", rpm=675000 // count,
                       note="private-note", verified_input=False)
                  for i, count in enumerate(counts, 1)]
        for verified in (False, True):
            for value in values:
                value["verified_input"] = verified
            marks.write_text("".join(json.dumps(value) + "\n" for value in values), encoding="utf-8")
            result = diag.analyze(self.path)["jerome"]
            self.assertEqual(result["physical_header"], "CFAN" if verified else None)
            self.assertEqual(result["status"], "confirmed_in_observed_conditions" if verified else "partial_support")

    def test_interruption_preserves_rows_and_specials_link(self):
        def captures():
            yield fixture(0x0FFF)
            raise KeyboardInterrupt

        self.assertEqual(diag.write_rows(self.path, captures()), (1, "interrupted"))
        with (self.path / "series.csv").open(newline="", encoding="utf8") as file:
            self.assertEqual(next(csv.DictReader(file))["fan5_raw_count"], "4095")
        out = self.path / "report"
        out.mkdir()
        diag.write_reports(self.path, out)
        with (out / "specials.csv").open(newline="", encoding="utf8") as file:
            self.assertEqual([row["sample"] for row in csv.DictReader(file)], ["1", "1", "1"])

    def test_bundle_integrity_and_privacy(self):
        path = self.series([0x0FFF, 0xFFFF])
        rows = [json.loads(line) for line in path.read_text().splitlines()]
        for row in rows:
            row.update(hostname="private-host", notes="private-note", local_path="/home/private-user",
                       ip="192.0.2.19", mac="02:00:00:01:02:03", serial="private-number")
            row["diagnostic"]["registers"]["ff"] = 176
        path.write_text("\n".join(map(json.dumps, rows)) + "\n", encoding="utf-8")
        (self.path / "marks.jsonl").write_text(
            '{"sample":1,"rpm":1000,"source":"optical","note":"private-note"}\n', encoding="utf-8")
        (self.path / "private.key").write_text("private-key", encoding="utf-8")
        (self.path / "doctor.json").write_text("private-log", encoding="utf-8")
        bundle = diag.write_bundle(self.path, self.path / "test.zip")
        with ZipFile(bundle) as archive:
            self.assertIsNone(archive.testzip())
            sums = dict(line.split("  ", 1)[::-1] for line in archive.read("SHA256SUMS").decode().splitlines())
            self.assertEqual(set(sums) | {"SHA256SUMS"}, set(archive.namelist()))
            for name, sha in sums.items():
                body = archive.read(name)
                self.assertEqual(hashlib.sha256(body).hexdigest(), sha)
                for secret in ("private-", "192.0.2.19", "02:00:00:01:02:03"):
                    self.assertNotIn(secret.encode(), body, name)
            self.assertIn(b"synthetic=2", archive.read("report-en.md"))
            self.assertIn("Пассивное исследование", archive.read("report-ru.md").decode())
            self.assertIn("Hi Jérôme", archive.read("reply-draft-en.md").decode())
            self.assertNotIn("ff", json.loads(archive.read("series.jsonl").splitlines()[0])["diagnostic"]["registers"])
            with archive.open("docs/it8617e-followup/all-calls.csv") as data:
                self.assertEqual(len(data.read().splitlines()), 37)

    def test_collect_all_and_regenerate_archive_with_fake_source(self):
        class FakeLive:
            def capture(self):
                return fixture(700)

        path = self.path / "run"
        args = SimpleNamespace(output=path, duration=20, interval=5, phase="idle")
        with (patch.object(diag, "doctor", return_value={"ready": True}),
              patch.object(diag.time, "sleep"),
              patch.object(diag, "timed_samples", return_value=iter([fixture(450), fixture(500, 2)]))):
            self.assertEqual(diag.observation(args, FakeLive(), True), 0)
        for file in ("initial.json", "final.json", "analysis.json", "series.csv", "series.jsonl",
                     "comparison-historical.json", "comparison-profiles.json", "IT8617E-followup.zip"):
            self.assertTrue((path / file).is_file(), file)
        self.assertEqual(diag.main(["bundle", "--input", str(path)]), 0)
        self.assertEqual(diag.analyze(path)["jerome"]["status"], "partial_support")


if __name__ == "__main__":
    unittest.main()
