// SPDX-License-Identifier: GPL-2.0
/* Experimental, board-specific diagnostic. No writes to HWM data port. */
#include <linux/module.h>
#include <linux/dmi.h>
#include <linux/acpi.h>
#include <linux/ioport.h>
#include <linux/io.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/mutex.h>
#include <linux/delay.h>

#define DRV "alx_it8617_probe"
#define IDX 0x0a35
#define DAT 0x0a36
static struct kobject *probe_kobj;
static DEFINE_MUTEX(probe_lock);

/* Register selection is an I/O write, not a write of register contents. */
static u8 read_reg(u8 reg)
{
    outb(reg, IDX);
    return inb(DAT);
}





#define REG_BANK       0x06
#define REG_MAIN_CTRL  0x13
#define REG_FAN_CTRL   0x14
#define REG_PWM2_CTRL  0x16
#define REG_PWM2_DUTY  0x6b

#define AUTO_BIT       0x80
#define BANK_MASK      0x60
#define TEST_MS        1500

static bool bench_only;
static bool attempted;

module_param(bench_only, bool, 0400);
MODULE_PARM_DESC(bench_only,
    "Enable experimental bench test with independent CPU cooling");

static bool bank_zero(void)
{
    return !(read_reg(REG_BANK) & BANK_MASK);
}

static bool profile_matches(void)
{
    return bank_zero() &&
        read_reg(REG_MAIN_CTRL) == 0x60 &&
        read_reg(REG_FAN_CTRL) == 0xc0 &&
        read_reg(REG_PWM2_CTRL) == 0x90 &&
        read_reg(REG_PWM2_DUTY) == 0x50 &&
        bank_zero();
}

static bool write_checked(u8 reg, u8 value)
{
    if (!bank_zero())
        return false;

    outb(reg, IDX);
    outb(value, DAT);

    return bank_zero() && read_reg(reg) == value;
}

static ssize_t snapshot_show(struct kobject *kobj,
                             struct kobj_attribute *attr,
                             char *buf)
{
    u8 bank, ctrl = 0, duty = 0;
    bool ready = false;

    mutex_lock(&probe_lock);

    bank = read_reg(REG_BANK);

    if (!(bank & BANK_MASK)) {
        ctrl = read_reg(REG_PWM2_CTRL);
        duty = read_reg(REG_PWM2_DUTY);
        ready = profile_matches();
    }

    mutex_unlock(&probe_lock);

    return sysfs_emit(buf,
        "version=0.3.0\n"
        "bank_raw=0x%02x\n"
        "bank=%u\n"
        "pwm2_ctrl_candidate=0x%02x\n"
        "pwm2_duty_candidate=0x%02x\n"
        "profile_matches=%s\n"
        "bench_enabled=%s\n"
        "register_map=experimental\n",
        bank, (bank & BANK_MASK) >> 5,
        ctrl, duty,
        ready ? "yes" : "no",
        bench_only ? "yes" : "no");
}

static ssize_t test_store(struct kobject *kobj,
                          struct kobj_attribute *attr,
                          const char *buf, size_t count)
{
    u8 old_ctrl, old_duty, manual_ctrl;
    bool test_ok = false;
    bool restored = false;
    bool duty_attempted = false;
    int ret = -EIO;

    if (!bench_only)
        return -EPERM;

    if (!sysfs_streq(buf, "INDEPENDENT_COOLING_CONFIRMED"))
        return -EINVAL;

    mutex_lock(&probe_lock);

    if (attempted) {
        ret = -EBUSY;
        goto out;
    }

    if (!profile_matches()) {
        ret = -EINVAL;
        goto out;
    }

    attempted = true;

    old_ctrl = read_reg(REG_PWM2_CTRL);
    old_duty = read_reg(REG_PWM2_DUTY);

    manual_ctrl = old_ctrl & ~AUTO_BIT;

    if (old_ctrl != 0x90 || old_duty != 0x50)
        goto out;

    pr_warn(DRV ": experimental PWM transaction started\n");

    if (!write_checked(REG_PWM2_CTRL, manual_ctrl))
        goto restore;

    duty_attempted = true;

    if (!write_checked(REG_PWM2_DUTY, 0xff))
        goto restore;

    msleep(TEST_MS);

    test_ok = bank_zero() &&
        read_reg(REG_PWM2_CTRL) == manual_ctrl &&
        read_reg(REG_PWM2_DUTY) == 0xff;

restore:
    if (bank_zero()) {
        u8 current_ctrl = read_reg(REG_PWM2_CTRL);

        if (current_ctrl == manual_ctrl) {
            if (duty_attempted)
                write_checked(REG_PWM2_DUTY, old_duty);

            write_checked(REG_PWM2_CTRL, old_ctrl);
        }

        restored = bank_zero() &&
            read_reg(REG_PWM2_CTRL) == old_ctrl &&
            read_reg(REG_PWM2_DUTY) == old_duty;
    }

    pr_warn(DRV ": test_ok=%u restored=%u\n",
            test_ok, restored);

    if (!restored)
        pr_err(DRV ": RESTORE NOT VERIFIED; "
               "stop experiment and power down safely\n");

    if (test_ok && restored)
        ret = count;

out:
    mutex_unlock(&probe_lock);
    return ret;
}

static struct kobj_attribute snapshot_attr =
    __ATTR(snapshot, 0400, snapshot_show, NULL);

static struct kobj_attribute test_attr =
    __ATTR(test, 0200, NULL, test_store);

static int __init probe_init(void)
{
    struct resource res = {
        .start = IDX, .end = DAT, .flags = IORESOURCE_IO, .name = DRV,
    };
    const char *board = dmi_get_system_info(DMI_BOARD_NAME);
    const char *vendor = dmi_get_system_info(DMI_BOARD_VENDOR);
    int err;

    if (!board || strcmp(board, "81B3") || !vendor ||
        (strcmp(vendor, "HP") && strcmp(vendor, "Hewlett-Packard"))) {
        pr_err(DRV ": unsupported board; no I/O attempted\n");
        return -ENODEV;
    }
    /* Device identity 0x8617 was verified separately with stock it87. */
    err = acpi_check_resource_conflict(&res);
    if (err) {
        pr_err(DRV ": ACPI resource conflict (%d); no I/O attempted\n", err);
        return err;
    }
    if (!request_region(IDX, 2, DRV)) {
        pr_err(DRV ": I/O ports busy; no I/O attempted\n");
        return -EBUSY;
    }
    probe_kobj = kobject_create_and_add(DRV, kernel_kobj);
    if (!probe_kobj) {
        err = -ENOMEM;
        goto release_ports;
    }
    err = sysfs_create_file(probe_kobj, &snapshot_attr.attr);
    if (err) {
        kobject_put(probe_kobj);
        goto release_ports;
    }
    if (bench_only) {
        err = sysfs_create_file(probe_kobj, &test_attr.attr);
        if (err) {
            sysfs_remove_file(probe_kobj, &snapshot_attr.attr);
            kobject_put(probe_kobj);
            goto release_ports;
        }
    }

    pr_info(DRV ": loaded; bench_only=%u\n", bench_only);
    return 0;
release_ports:
    release_region(IDX, 2);
    return err;
}

static void __exit probe_exit(void)
{
    if (bench_only)
        sysfs_remove_file(probe_kobj, &test_attr.attr);
    sysfs_remove_file(probe_kobj, &snapshot_attr.attr);
    kobject_put(probe_kobj);
    release_region(IDX, 2);
    pr_info(DRV ": unloaded\n");
}
module_init(probe_init);
module_exit(probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("HP 81B3 IT8617 bank-aware tachometer and PWM diagnostic");
MODULE_VERSION("0.3.0");
