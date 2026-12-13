// SPDX-License-Identifier: GPL-2.0
/*
 * HP 81B3 diagnostic and simulated PWM transaction watchdog.
 * Real HWM data-port writes are deliberately not implemented.
 */
#include <linux/module.h>
#include <linux/dmi.h>
#include <linux/acpi.h>
#include <linux/ioport.h>
#include <linux/io.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/jiffies.h>
#include <linux/ktime.h>

#define DRV "alx_it8617_probe"
#define VERSION "0.4.0"
#ifndef ALX_SOURCE_SHA256
#define ALX_SOURCE_SHA256 "unavailable"
#endif
#define IDX 0x0a35
#define DAT 0x0a36
#define REG_BANK 0x06
#define BANK_MASK 0x60
#define REG_MARKER 0x4e
#define SAMPLE_NS NSEC_PER_SEC
#define TACH_TRIES 3
#define AUTO_BIT 0x80
#define WATCHDOG_MS 100
#define HEARTBEAT_MS 600
#define TEST_MS 1500
#define START_MAX_MC 55000
#define ABORT_TEMP_MC 60000

static struct kobject *probe_kobj;
static DEFINE_MUTEX(probe_lock);
static bool bench_only;
module_param(bench_only, bool, 0400);
MODULE_PARM_DESC(bench_only, "Use isolated simulation; no hardware I/O");

/* All backend and transaction state is serialized by probe_lock. */
struct pwm_state {
    u8 ctrl;
    u8 duty;
};

enum injection {
    INJECT_NONE,
    INJECT_READ,
    INJECT_START_CTRL,
    INJECT_START_DUTY,
    INJECT_RESTORE_CTRL,
    INJECT_RESTORE_DUTY,
    INJECT_RESTORE_READ,
};

static struct {
    struct pwm_state regs;
    u8 bank;
    enum injection inject;
} sim = { .regs = { 0x90, 0x50 } };

static struct {
    struct pwm_state saved;
    struct pwm_state expected;
    bool active;
    bool fault;
    bool sensor_valid;
    int temperature_mc;
    unsigned long heartbeat;
    unsigned long deadline;
    const char *result;
    const char *restore;
} txn = { .result = "not_started", .restore = "not_attempted" };

static void watchdog_fn(struct work_struct *work);
static DECLARE_DELAYED_WORK(watchdog_work, watchdog_fn);

static bool consume_injection(enum injection kind)
{
    if (sim.inject != kind)
        return false;
    sim.inject = INJECT_NONE;
    return true;
}

/* Index selection only. No outb to DAT anywhere in the real backend. */
static u8 hw_read(u8 reg)
{
    outb(reg, IDX);
    return inb(DAT);
}

static int sim_read(struct pwm_state *state, bool restoring)
{
    if (!bench_only)
        return -EPERM;
    if (sim.bank || consume_injection(INJECT_READ) ||
        (restoring && consume_injection(INJECT_RESTORE_READ)))
        return -EIO;
    *state = sim.regs;
    return 0;
}

static int sim_write(bool ctrl, u8 val, bool restoring)
{
    enum injection kind;

    if (!bench_only)
        return -EPERM;
    if (sim.bank)
        return -EIO;
    kind = restoring ? (ctrl ? INJECT_RESTORE_CTRL : INJECT_RESTORE_DUTY) :
                       (ctrl ? INJECT_START_CTRL : INJECT_START_DUTY);
    if (consume_injection(kind))
        return -EIO;
    if (ctrl)
        sim.regs.ctrl = val;
    else
        sim.regs.duty = val;
    if ((ctrl ? sim.regs.ctrl : sim.regs.duty) != val)
        return -EIO;
    return 0;
}

static bool same_state(const struct pwm_state *a, const struct pwm_state *b)
{
    return a->ctrl == b->ctrl && a->duty == b->duty;
}

static void finish_locked(const char *reason)
{
    struct pwm_state observed;
    int ctrl_ret, duty_ret, read_ret;

    if (!txn.active)
        return;

    /* Simulate restoring both values, even after a partial entry failure.
     * This ordering is not approved for physical hardware.
     */
    duty_ret = sim_write(false, txn.saved.duty, true);
    ctrl_ret = sim_write(true, txn.saved.ctrl, true);
    read_ret = sim_read(&observed, true);
    txn.active = false;
    txn.result = reason;
    if (ctrl_ret || duty_ret || read_ret ||
        !same_state(&observed, &txn.saved)) {
        txn.fault = true;
        txn.restore = "failed";
        pr_err(DRV ": SIMULATION restore unverified: reason=%s ctrl=%d duty=%d read=%d; latched\n",
               reason, ctrl_ret, duty_ret, read_ret);
    } else {
        txn.restore = "verified";
        pr_info(DRV ": simulation restored: reason=%s\n", reason);
    }
}

static void check_locked(void)
{
    struct pwm_state observed;

    if (!txn.active)
        return;
    if (!txn.sensor_valid) {
        finish_locked("sensor_error");
    } else if (txn.temperature_mc >= ABORT_TEMP_MC) {
        finish_locked("overtemperature");
    } else if (time_after_eq(jiffies, txn.heartbeat +
               msecs_to_jiffies(HEARTBEAT_MS))) {
        finish_locked("heartbeat_timeout");
    } else if (sim_read(&observed, false)) {
        finish_locked("backend_read_error");
    } else if (!same_state(&observed, &txn.expected)) {
        finish_locked("firmware_interference");
    } else if (time_after_eq(jiffies, txn.deadline)) {
        finish_locked("completed");
    }
}

static int start_locked(void)
{
    struct pwm_state observed;

    if (txn.fault)
        return -EIO;
    if (txn.active)
        return -EBUSY;
    if (!txn.sensor_valid || txn.temperature_mc > START_MAX_MC ||
        time_after_eq(jiffies, txn.heartbeat +
                      msecs_to_jiffies(HEARTBEAT_MS)))
        return -EAGAIN;
    if (sim_read(&txn.saved, false)) {
        txn.result = "start_read_error";
        return -EIO;
    }
    if (txn.saved.ctrl != 0x90) {
        txn.result = "unexpected_profile";
        return -EINVAL;
    }
    txn.expected.ctrl = txn.saved.ctrl & ~AUTO_BIT;
    txn.expected.duty = 0xff;
    txn.active = true; /* Partial entry also requires rollback. */
    txn.result = "running";
    txn.restore = "pending";
    txn.deadline = jiffies + msecs_to_jiffies(TEST_MS);

    if (sim_write(true, txn.expected.ctrl, false) ||
        sim_write(false, txn.expected.duty, false) ||
        sim_read(&observed, false) ||
        !same_state(&observed, &txn.expected)) {
        finish_locked("start_write_error");
        return -EIO;
    }
    mod_delayed_work(system_wq, &watchdog_work,
                     msecs_to_jiffies(WATCHDOG_MS));
    pr_info(DRV ": simulation started\n");
    return 0;
}

static void watchdog_fn(struct work_struct *work)
{
    mutex_lock(&probe_lock);
    check_locked();
    if (txn.active)
        schedule_delayed_work(&watchdog_work,
                              msecs_to_jiffies(WATCHDOG_MS));
    mutex_unlock(&probe_lock);
}

/* SBPEI tables from both F.21 and F.35; see docs/bios-evidence.md.
 * Only compare bank-zero values; do not program the firmware tables.
 */
static const u8 profile_regs[] = {
    0x0c, 0x13, 0x14, 0x15, 0x16, 0x17, 0x63, 0x6b, 0x73,
};
static const u8 bios_profiles[][ARRAY_SIZE(profile_regs)] = {
    { 0x00, 0x60, 0xc0, 0x00, 0x90, 0x90, 0x80, 0x50, 0x46 },
    { 0x00, 0x60, 0xc0, 0x00, 0x90, 0x84, 0x80, 0x6e, 0x28 },
    { 0x00, 0x60, 0xc0, 0x00, 0x90, 0x80, 0x80, 0x91, 0x84 },
};

static unsigned int identify_profile(const u8 *values)
{
    size_t i;

    for (i = 0; i < ARRAY_SIZE(bios_profiles); i++)
        if (!memcmp(values, bios_profiles[i], ARRAY_SIZE(profile_regs)))
            return i + 1;
    return 0;
}

/* Setup rejects these three counts before dividing. A BIOS-equivalent
 * result is not proof of actual RPM or mapping to a physical connector.
 */
static bool bios_count_valid(u16 count, bool sample_valid)
{
    return sample_valid && count && count != 0x0fff && count != 0xffff;
}

/* Additional raw initialization bytes from SBPEI in both BIOS images.
 * Their semantics depend on the controller mode and are not an ABI.
 * Do not interpret them as live duty or program them.
 */
static const u8 curve_regs[] = {
    0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76,
};
static const u8 bios_curves[][ARRAY_SIZE(curve_regs)] = {
    { 0x00, 0x2a, 0x5a, 0x50, 0x28, 0x02, 0x0f,
      0x00, 0x2a, 0x5a, 0x46, 0x10, 0x02, 0x0f },
    { 0x00, 0x2c, 0x4b, 0x6e, 0x95, 0x03, 0x0f,
      0x00, 0x2d, 0x46, 0x28, 0xbc, 0x02, 0x0f },
    { 0x00, 0x2a, 0x5a, 0x91, 0x10, 0x02, 0x0f,
      0x00, 0x2a, 0x32, 0x84, 0x78, 0x02, 0x0f },
};

/* F.21/F.35 sensor reads and existing firmware profile reads only. */
static const u8 sensor_regs[] = {
    0x20, 0x21, 0x22, 0x24, 0x25, 0x26,
    0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e,
};
static const struct {
    u8 channel, high, low;
} tach_regs[] = {
    { 2, 0x19, 0x0e }, { 3, 0x1a, 0x0f }, { 5, 0x83, 0x82 },
};

struct tach_sample {
    u8 reads[TACH_TRIES][5];
    unsigned int attempts;
    bool stable;
    u16 count;
};

static struct diagnosis {
    u64 started_ns, ended_ns;
    u8 bank_before, bank_after, marker_before, marker_after;
    bool bank_changed, marker_changed, marker_started, marker_ended, profile_read;
    bool profile_stable, curve_read, curve_stable, sensors_read;
    u8 profile[ARRAY_SIZE(profile_regs)], curve[ARRAY_SIZE(curve_regs)];
    u8 sensors[ARRAY_SIZE(sensor_regs)];
    struct tach_sample tach[ARRAY_SIZE(tach_regs)];
} diagnosis;

static bool check_bank(struct diagnosis *s)
{
    s->bank_after = hw_read(REG_BANK);
    s->bank_changed |= s->bank_after != s->bank_before;
    return !s->bank_changed;
}

static void check_marker(struct diagnosis *s)
{
    s->marker_after = hw_read(REG_MARKER);
    s->marker_ended = true;
    s->marker_changed |= s->marker_after != s->marker_before;
}

/* Setup uses selector zero. The other deliberately sampled state is
 * the exact marker in the existing F.21 series and the Fan5 experiment.
 */
static bool experimental_context(struct diagnosis *s)
{
    check_marker(s);
    return !s->marker_changed &&
           (s->marker_before == 0x3f || !(s->marker_before & 0x07)) &&
           check_bank(s);
}

/* Preserve the BIOS high/low order. Require overlapping high/low
 * pairs to agree, with a final high guard. This assumes no latch and
 * cannot detect an intervening change that returns to the same value.
 */
static void hw_tach(struct diagnosis *s, size_t i)
{
    struct tach_sample *t = &s->tach[i];
    u8 high = tach_regs[i].high, low = tach_regs[i].low;
    u8 *r;

    while (t->attempts < TACH_TRIES) {
        r = t->reads[t->attempts++];
        r[0] = hw_read(high);
        r[1] = hw_read(low);
        r[2] = hw_read(high);
        r[3] = hw_read(low);
        r[4] = hw_read(high);
        t->count = ((u16)r[0] << 8) | r[1];
        if (!check_bank(s))
            return;
        if (r[0] == r[2] && r[2] == r[4] && r[1] == r[3]) {
            t->stable = true;
            return;
        }
    }
}

static void read_regs(const u8 *regs, u8 *values, size_t len)
{
    size_t i;

    for (i = 0; i < len; i++)
        values[i] = hw_read(regs[i]);
}

static const char *context_status(const struct diagnosis *s)
{
    if (s->bank_changed)
        return "bank_changed";
    if (s->bank_before & BANK_MASK)
        return "bank_unsupported";
    if (s->marker_changed)
        return "marker_changed";
    return "consistent";
}

/* Hold probe_lock. Both ABIs share one on-demand, bounded-rate sample. */
static const struct diagnosis *get_diagnosis(void)
{
    struct diagnosis *s = &diagnosis;
    u8 profile_second[ARRAY_SIZE(profile_regs)];
    u8 curve_second[ARRAY_SIZE(curve_regs)];
    u64 now = ktime_get_ns();
    size_t i;

    if (s->ended_ns && now - s->ended_ns < SAMPLE_NS)
        return s;

    memset(s, 0, sizeof(*s));
    s->started_ns = now;
    s->bank_before = hw_read(REG_BANK);
    if (s->bank_before & BANK_MASK)
        goto done;
    s->marker_before = hw_read(REG_MARKER);
    s->marker_started = true;
    if (!check_bank(s))
        goto done;
    read_regs(profile_regs, s->profile, ARRAY_SIZE(profile_regs));
    s->profile_read = true;
    for (i = 0; i < ARRAY_SIZE(tach_regs); i++) {
        if (!check_bank(s))
            goto done;
        if (tach_regs[i].channel == 5 && !experimental_context(s))
            continue;
        hw_tach(s, i);
    }
    if (!check_bank(s))
        goto done;
    read_regs(curve_regs, s->curve, ARRAY_SIZE(curve_regs));
    s->curve_read = true;
    if (!check_bank(s))
        goto done;
    read_regs(curve_regs, curve_second, ARRAY_SIZE(curve_regs));
    s->curve_stable = !memcmp(s->curve, curve_second, sizeof(s->curve));
    if (!check_bank(s))
        goto done;
    read_regs(profile_regs, profile_second, ARRAY_SIZE(profile_regs));
    s->profile_stable = !memcmp(s->profile, profile_second, sizeof(s->profile));
    if (!check_bank(s))
        goto done;
    if (experimental_context(s)) {
        read_regs(sensor_regs, s->sensors, ARRAY_SIZE(sensor_regs));
        s->sensors_read = true;
    }
    if (check_bank(s))
        check_marker(s);
done:
    check_bank(s);
    s->ended_ns = ktime_get_ns();
    return s;
}

static ssize_t hardware_snapshot(char *buf)
{
    const struct diagnosis *s = get_diagnosis();
    const u8 *values = s->profile, *curve = s->curve;
    bool valid = s->profile_stable && !s->bank_changed && s->marker_ended &&
                 !s->marker_changed;
    bool v2 = s->tach[0].stable, v3 = s->tach[1].stable, rpm2, rpm3;
    u16 t2 = v2 ? s->tach[0].count : 0, t3 = v3 ? s->tach[1].count : 0;
    bool curve_valid = false, curve_matches = false;
    unsigned int profile = 0;
    ssize_t n;
    size_t i;

    if (valid) {
        profile = identify_profile(values);
        /* The two overlapping bytes must agree with the base snapshot. */
        curve_valid = s->curve_stable && curve[3] == values[7] &&
                      curve[10] == values[8];
        curve_matches = curve_valid && profile &&
                        !memcmp(curve, bios_curves[profile - 1], sizeof(s->curve));
    }

    n = sysfs_emit(buf,
        "version=" VERSION "\nmode=hardware_readonly\n"
        "hardware_writes=disabled\nbench_enabled=no\n"
        "register_map=experimental\nbank_raw=0x%02x\n"
        "snapshot_valid=%s\nprofile_matches=%s\n"
        "hardware_control=unavailable\n"
        "control_blockers=channel,polarity,mode_semantics,ownership,independent_cooling\n",
        s->bank_before, valid ? "yes" : "no", profile == 1 ? "yes" : "no");
    if (!valid)
        return n;

    n += sysfs_emit_at(buf, n,
        "bios_profile=%u\nreg_4e=0x%02x\n"
        "curve_snapshot_valid=%s\ncurve_matches_bios=%s\n",
        profile, s->marker_before, curve_valid ? "yes" : "no",
        curve_matches ? "yes" : "no");
    for (i = 0; i < ARRAY_SIZE(profile_regs); i++)
        n += sysfs_emit_at(buf, n, "reg_%02x=0x%02x\n",
                           profile_regs[i], values[i]);
    if (curve_valid)
        for (i = 0; i < ARRAY_SIZE(curve_regs); i++)
            n += sysfs_emit_at(buf, n, "curve_%02x=0x%02x\n",
                               curve_regs[i], curve[i]);
    rpm2 = bios_count_valid(t2, v2);
    rpm3 = bios_count_valid(t3, v3);
    n += sysfs_emit_at(buf, n,
        "pwm2_ctrl_candidate=0x%02x\npwm2_duty_candidate=0x%02x\n"
        "fan2_count=%u\nfan2_sample_valid=%s\n"
        "fan3_count=%u\nfan3_sample_valid=%s\n"
        "fan2_bios_rpm_valid=%s\nfan3_bios_rpm_valid=%s\n",
        values[4], values[7], t2, v2 ? "yes" : "no",
        t3, v3 ? "yes" : "no", rpm2 ? "yes" : "no", rpm3 ? "yes" : "no");
    if (rpm2)
        n += sysfs_emit_at(buf, n, "fan2_bios_rpm=%u\n", 675000U / t2);
    if (rpm3)
        n += sysfs_emit_at(buf, n, "fan3_bios_rpm=%u\n", 675000U / t3);
    return n;
}

static ssize_t diagnostic_show(struct kobject *kobj,
                               struct kobj_attribute *attr, char *buf)
{
    const struct diagnosis *s;
    ssize_t n;
    size_t i, j;

    mutex_lock(&probe_lock);
    s = get_diagnosis();
    n = sysfs_emit(buf,
        "schema=1\nversion=" VERSION "\nsource_sha256=" ALX_SOURCE_SHA256 "\n"
        "mode=hardware_readonly\nstarted_ns=%llu\nended_ns=%llu\n"
        "context=%s\nbank_before=0x%02x\nbank_after=0x%02x\n"
        "reg_4f_status=excluded_unverified\nprofile_stable=%u\ncurve_stable=%u\n",
        s->started_ns, s->ended_ns, context_status(s),
        s->bank_before, s->bank_after, s->profile_stable,
        s->curve_stable && s->curve[3] == s->profile[7] &&
        s->curve[10] == s->profile[8]);
    if (s->marker_started)
        n += sysfs_emit_at(buf, n, "marker_before=0x%02x\n", s->marker_before);
    if (s->marker_ended)
        n += sysfs_emit_at(buf, n, "marker_after=0x%02x\n", s->marker_after);
    if (s->profile_read)
        for (i = 0; i < ARRAY_SIZE(profile_regs); i++)
            n += sysfs_emit_at(buf, n, "reg_%02x=0x%02x\n",
                               profile_regs[i], s->profile[i]);
    if (s->curve_read)
        for (i = 0; i < ARRAY_SIZE(curve_regs); i++)
            n += sysfs_emit_at(buf, n, "curve_%02x=0x%02x\n",
                               curve_regs[i], s->curve[i]);
    if (s->sensors_read)
        for (i = 0; i < ARRAY_SIZE(sensor_regs); i++)
            n += sysfs_emit_at(buf, n, "reg_%02x=0x%02x\n",
                               sensor_regs[i], s->sensors[i]);
    for (i = 0; i < ARRAY_SIZE(tach_regs); i++) {
        const struct tach_sample *t = &s->tach[i];
        unsigned int ch = tach_regs[i].channel;

        n += sysfs_emit_at(buf, n, "fan%u_status=%s\n", ch,
                           !t->attempts ? "unavailable" :
                           t->stable ? "stable" : "unstable");
        for (j = 0; j < t->attempts; j++) {
            const u8 *r = t->reads[j];

            n += sysfs_emit_at(buf, n, "fan%u_try%zu=%02x,%02x,%02x,%02x,%02x\n",
                               ch, j + 1, r[0], r[1], r[2], r[3], r[4]);
        }
    }
    mutex_unlock(&probe_lock);
    return n;
}

static ssize_t snapshot_show(struct kobject *kobj,
                             struct kobj_attribute *attr, char *buf)
{
    ssize_t ret;

    mutex_lock(&probe_lock);
    if (!bench_only) {
        ret = hardware_snapshot(buf);
    } else {
        ret = sysfs_emit(buf,
            "version=" VERSION "\nmode=simulation_only\nhardware_writes=disabled\n"
            "bench_enabled=yes\nactive=%s\nsensor_valid=%s\n"
            "temperature_mC=%d\nsim_ctrl=0x%02x\nsim_duty=0x%02x\n"
            "sim_bank=%u\nsaved_ctrl=0x%02x\nsaved_duty=0x%02x\n"
            "result=%s\nrestore=%s\nfault_latched=%s\n",
            txn.active ? "yes" : "no", txn.sensor_valid ? "yes" : "no",
            txn.temperature_mc, sim.regs.ctrl, sim.regs.duty, sim.bank,
            txn.saved.ctrl, txn.saved.duty, txn.result, txn.restore,
            txn.fault ? "yes" : "no");
    }
    mutex_unlock(&probe_lock);
    return ret;
}

static ssize_t test_store(struct kobject *kobj,
                          struct kobj_attribute *attr,
                          const char *buf, size_t count)
{
    ssize_t ret = count;
    int temp, err;

    if (!bench_only)
        return -EPERM;
    mutex_lock(&probe_lock);
    check_locked();

    if (!strncmp(buf, "temp ", 5)) {
        if (kstrtoint(buf + 5, 10, &temp) || temp < 0 || temp > 125000) {
            txn.sensor_valid = false;
            finish_locked("sensor_error");
            ret = -EINVAL;
        } else {
            txn.temperature_mc = temp;
            txn.sensor_valid = true;
            txn.heartbeat = jiffies;
            check_locked();
        }
    } else if (sysfs_streq(buf, "start_simulation")) {
        err = start_locked();
        if (err)
            ret = err;
    } else if (sysfs_streq(buf, "abort")) {
        finish_locked("manual_abort");
    } else if (sysfs_streq(buf, "sensor_error")) {
        txn.sensor_valid = false;
        finish_locked("sensor_error");
    } else if (txn.fault) {
        ret = -EIO;
    } else if (sysfs_streq(buf, "simulate_firmware_change") && txn.active) {
        sim.regs.ctrl = 0x91;
        check_locked();
    } else if (sysfs_streq(buf, "simulate_bank_change") && txn.active) {
        sim.bank = 1;
        check_locked();
    } else if (sysfs_streq(buf, "inject_read_error")) {
        sim.inject = INJECT_READ;
        check_locked();
    } else if (sysfs_streq(buf, "inject_start_ctrl_error") && !txn.active) {
        sim.inject = INJECT_START_CTRL;
    } else if (sysfs_streq(buf, "inject_start_duty_error") && !txn.active) {
        sim.inject = INJECT_START_DUTY;
    } else if (sysfs_streq(buf, "inject_restore_ctrl_error") && txn.active) {
        sim.inject = INJECT_RESTORE_CTRL;
    } else if (sysfs_streq(buf, "inject_restore_duty_error") && txn.active) {
        sim.inject = INJECT_RESTORE_DUTY;
    } else if (sysfs_streq(buf, "inject_restore_read_error") && txn.active) {
        sim.inject = INJECT_RESTORE_READ;
    } else if (sysfs_streq(buf, "simulate_alternate_baseline") && !txn.active) {
        sim.regs.duty = 0x46;
    } else {
        ret = -EINVAL;
    }

    mutex_unlock(&probe_lock);
    return ret;
}

static struct kobj_attribute snapshot_attr =
    __ATTR(snapshot, 0400, snapshot_show, NULL);
static struct kobj_attribute diagnostic_attr =
    __ATTR(diagnostic, 0400, diagnostic_show, NULL);
static struct kobj_attribute test_attr =
    __ATTR(test, 0200, NULL, test_store);

static int __init probe_init(void)
{
    struct resource res = {
        .start = IDX, .end = DAT, .flags = IORESOURCE_IO, .name = DRV,
    };
    const char *board, *vendor;
    int err;

    /* Isolated simulation needs neither matching DMI nor I/O reservation. */
    if (!bench_only) {
        board = dmi_get_system_info(DMI_BOARD_NAME);
        vendor = dmi_get_system_info(DMI_BOARD_VENDOR);
        if (!board || strcmp(board, "81B3") || !vendor ||
            (strcmp(vendor, "HP") && strcmp(vendor, "Hewlett-Packard")))
            return -ENODEV;
        err = acpi_check_resource_conflict(&res);
        if (err)
            return err;
        if (!request_region(IDX, 2, DRV))
            return -EBUSY;
    }
    probe_kobj = kobject_create_and_add(DRV, kernel_kobj);
    if (!probe_kobj) {
        err = -ENOMEM;
        goto release_ports;
    }
    err = sysfs_create_file(probe_kobj, &snapshot_attr.attr);
    if (err)
        goto put_kobj;
    err = sysfs_create_file(probe_kobj, bench_only ? &test_attr.attr :
                                                    &diagnostic_attr.attr);
    if (err) {
        sysfs_remove_file(probe_kobj, &snapshot_attr.attr);
        goto put_kobj;
    }
    pr_info(DRV ": loaded; bench_only=%u; hardware_writes=disabled\n", bench_only);
    return 0;

put_kobj:
    kobject_put(probe_kobj);
release_ports:
    if (!bench_only)
        release_region(IDX, 2);
    return err;
}

static void __exit probe_exit(void)
{
    sysfs_remove_file(probe_kobj, bench_only ? &test_attr.attr :
                                              &diagnostic_attr.attr);
    sysfs_remove_file(probe_kobj, &snapshot_attr.attr);
    mutex_lock(&probe_lock);
    finish_locked("module_unload");
    mutex_unlock(&probe_lock);
    cancel_delayed_work_sync(&watchdog_work);
    kobject_put(probe_kobj);
    if (!bench_only)
        release_region(IDX, 2);
    pr_info(DRV ": unloaded\n");
}

module_init(probe_init);
module_exit(probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("ALX IT8617 read-only diagnostics and isolated watchdog");
MODULE_VERSION(VERSION);
MODULE_INFO(source_sha256, ALX_SOURCE_SHA256);
