import importlib.util
import unittest
from pathlib import Path

path = Path(__file__).resolve().parents[1] / "scripts" / "observe.py"
spec = importlib.util.spec_from_file_location("observe", path)
observe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(observe)


def baseline():
    d = {k: "0x00" for k in observe.FIELDS if k.startswith("reg_")}
    d.update(version="0.3.3", mode="hardware_readonly",
             hardware_writes="disabled", bench_enabled="no",
             snapshot_valid="yes", bank_raw="0x00", bios_profile="1",
             fan2_count="461", fan2_sample_valid="yes",
             fan2_bios_rpm_valid="yes", fan2_bios_rpm=str(675000 // 461),
             fan3_count="323", fan3_sample_valid="yes",
             fan3_bios_rpm_valid="yes", fan3_bios_rpm=str(675000 // 323))
    return d


def parse(d):
    return observe.parse_snapshot("\n".join(f"{k}={v}" for k, v in d.items()))


class ObservationTests(unittest.TestCase):
    def test_valid(self):
        self.assertEqual(parse(baseline())["fan2_bios_rpm"], "1464")

    def test_reject_wrong_mode_bank_or_version(self):
        for k, v in (("mode", "simulation_only"), ("hardware_writes", "enabled"),
                     ("bank_raw", "0x40"), ("version", "0.3.2"),
                     ("snapshot_valid", "no"), ("bench_enabled", "yes")):
            with self.subTest(key=k):
                d = baseline()
                d[k] = v
                with self.assertRaises(ValueError):
                    parse(d)

    def test_reject_missing_duplicate_or_wrong_rpm(self):
        d = baseline()
        del d["fan2_count"]
        with self.assertRaises(ValueError):
            parse(d)
        with self.assertRaises(ValueError):
            observe.parse_snapshot("version=0.3.3\nversion=0.3.3")
        d = baseline()
        d["fan2_bios_rpm"] = "1"
        with self.assertRaises(ValueError):
            parse(d)

    def test_invalid_counts(self):
        for count in (0, 0x0fff, 0xffff):
            with self.subTest(count=count):
                d = baseline()
                d["fan2_count"] = str(count)
                d["fan2_bios_rpm_valid"] = "no"
                del d["fan2_bios_rpm"]
                parse(d)
                d["fan2_bios_rpm"] = "0"
                with self.assertRaises(ValueError):
                    parse(d)

    def test_inconsistent_sample(self):
        d = baseline()
        d["fan3_sample_valid"] = "no"
        with self.assertRaises(ValueError):
            parse(d)
        d["fan3_bios_rpm_valid"] = "no"
        del d["fan3_bios_rpm"]
        parse(d)


def extended_baseline():
    d = baseline()
    d.update(version="0.3.4", hardware_control="unavailable",
             control_blockers="channel,polarity,mode_semantics,ownership,independent_cooling",
             reg_4e="0x2f", curve_snapshot_valid="yes", curve_matches_bios="yes",
             reg_6b="0x50", reg_73="0x46")
    d.update({k: f"0x{v:02x}" for k, v in
              zip(observe.CURVE_FIELDS, observe.PROFILES[0])})
    return d


class CurveTests(unittest.TestCase):
    def test_profile_match(self):
        self.assertEqual(parse(extended_baseline())["curve_matches_bios"], "yes")

    def test_mismatch_is_reported_not_overridden(self):
        d = extended_baseline()
        d["curve_69"] = "0x2b"
        with self.assertRaises(ValueError):
            parse(d)
        d["curve_matches_bios"] = "no"
        parse(d)

    def test_invalid_curve_is_omitted(self):
        d = extended_baseline()
        d.update(curve_snapshot_valid="no", curve_matches_bios="no")
        with self.assertRaises(ValueError):
            parse(d)
        for key in observe.CURVE_FIELDS:
            del d[key]
        parse(d)

    def test_incomplete_overlap_or_control_claim(self):
        for key, value in (("curve_68", None), ("curve_6b", "0x51"),
                           ("curve_73", "0x47"), ("hardware_control", "available"),
                           ("reg_4e", "0x100"), ("bios_profile", "4")):
            with self.subTest(key=key):
                d = extended_baseline()
                if value is None:
                    del d[key]
                else:
                    d[key] = value
                with self.assertRaises(ValueError):
                    parse(d)
