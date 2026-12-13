"""Compile the production sampler against a fake port backend on a build host."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("cc"), "requires a C compiler")
class KernelReads(unittest.TestCase):
    def test_bounded_sampling_and_legacy_abi(self):
        source = (ROOT / "alx_it8617_probe.c").read_text(encoding="utf-8")
        production = source[source.index("static const u8 profile_regs"):
                            source.index("static ssize_t diagnostic_show")]
        fake = r"""
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/types.h>
#define VERSION "0.4.0"
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define REG_BANK 0x06
#define BANK_MASK 0x60
#define REG_MARKER 0x4e
#define SAMPLE_NS 1000000000
#define TACH_TRIES 3
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint64_t u64;
static u8 registers[256], indexes[256];
static unsigned reads, h, l;
static u64 ticks;
static bool high_changes, low_changes, bank_flips, marker_flips;
static u64 ktime_get_ns(void) { return ++ticks; }
static u8 hw_read(u8 index)
{
    assert(reads < ARRAY_SIZE(indexes));
    indexes[reads++] = index;
    assert(index != 0x4f);
    if (index == 0x83) {
        h++;
        if (bank_flips)
            registers[REG_BANK] = 0x20;
        if (marker_flips)
            registers[REG_MARKER] = 0x2f;
        if (high_changes)
            return registers[index] ^ (h & 1);
    }
    if (index == 0x82 && low_changes)
        return registers[index] ^ (++l & 1);
    return registers[index];
}
static int sysfs_emit_at(char *buf, int n, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int ret = vsnprintf(buf + n, 4096 - n, fmt, args);
    va_end(args);
    return ret;
}
#define sysfs_emit(buf, ...) sysfs_emit_at(buf, 0, __VA_ARGS__)
"""
        tests = r"""
static void reset(void)
{
    ticks += SAMPLE_NS;
    reads = h = l = 0;
    high_changes = low_changes = bank_flips = marker_flips = false;
    registers[REG_BANK] = 0;
    registers[REG_MARKER] = 0x3f;
}

int main(void)
{
    const struct diagnosis *s;
    unsigned copied_reads, i;
    char buf[4096];

    for (i = 0; i < ARRAY_SIZE(profile_regs); i++)
        registers[profile_regs[i]] = bios_profiles[0][i];
    for (i = 0; i < ARRAY_SIZE(curve_regs); i++)
        registers[curve_regs[i]] = bios_curves[0][i];
    registers[0x83] = 0xf1;
    registers[0x82] = 0xfd;
    registers[0x19] = 0x0f;
    registers[0x0e] = 0xff;
    registers[0x1a] = 0x01;
    registers[0x0f] = 0x0e;
    reset();
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "consistent"));
    assert(s->tach[2].stable && s->tach[2].count == 0xf1fd && s->tach[2].attempts == 1);
    for (i = 0; i < reads && indexes[i] != 0x83; i++)
        assert(indexes[i] != 0x82);
    assert(i + 4 < reads && !memcmp(indexes + i, "\x83\x82\x83\x82\x83", 5));
    copied_reads = reads;
    hardware_snapshot(buf);
    assert(reads == copied_reads);
    assert(strstr(buf, "snapshot_valid=yes\n"));
    assert(strstr(buf, "curve_matches_bios=yes\n"));
    assert(strstr(buf, "fan2_count=4095\nfan2_sample_valid=yes\n"));
    assert(strstr(buf, "fan2_bios_rpm_valid=no\n"));
    assert(strstr(buf, "fan3_bios_rpm_valid=yes\n"));

    reset();
    high_changes = true;
    s = get_diagnosis();
    assert(!s->tach[2].stable && s->tach[2].attempts == 3 && h == 9);
    assert(s->tach[2].reads[2][0] != s->tach[2].reads[2][2]);
    reset();
    low_changes = true;
    s = get_diagnosis();
    assert(!s->tach[2].stable && s->tach[2].attempts == 3 && l == 6);
    assert(s->tach[2].reads[2][1] != s->tach[2].reads[2][3]);

    reset();
    bank_flips = true;
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "bank_changed"));
    assert(s->bank_before == 0 && s->bank_after == 0x20);
    assert(!s->tach[2].stable && s->tach[2].attempts == 1 && !s->sensors_read);
    hardware_snapshot(buf);
    assert(strstr(buf, "snapshot_valid=no\n"));

    reset();
    registers[REG_BANK] = 0x40;
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "bank_unsupported"));
    assert(reads == 2 && indexes[0] == REG_BANK && indexes[1] == REG_BANK);

    reset();
    marker_flips = true;
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "marker_changed"));
    assert(s->tach[2].stable && s->marker_before == 0x3f && s->marker_after == 0x2f);
    assert(!s->sensors_read);

    reset();
    registers[REG_MARKER] = 0x2f;
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "consistent"));
    assert(s->tach[0].stable && !s->tach[2].attempts && !s->sensors_read);

    reset();
    registers[REG_MARKER] = 0x38;
    s = get_diagnosis();
    assert(!strcmp(context_status(s), "consistent"));
    assert(s->tach[2].stable && s->sensors_read);
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as work:
            program = Path(work) / "sampler.c"
            program.write_text(fake + production + tests, encoding="utf-8")
            executable = Path(work) / "sampler"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            str(program), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)
