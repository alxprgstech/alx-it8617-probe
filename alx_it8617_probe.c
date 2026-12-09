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


static ssize_t snapshot_show(struct kobject *kobj,
                             struct kobj_attribute *attr, char *buf)
{
    static const u8 fan_lo[] = { 0x0d, 0x0e, 0x0f };
    static const u8 fan_hi[] = { 0x18, 0x19, 0x1a };
    static const u8 control_regs[] = {
        0x0c, 0x13, 0x14,
        0x15, 0x16, 0x17,
        0x63, 0x6b, 0x73
    };

    u8 lo[ARRAY_SIZE(fan_lo)];
    u8 hi[ARRAY_SIZE(fan_hi)];
    u8 raw[ARRAY_SIZE(control_regs)];
    ssize_t pos = 0;
    unsigned int i;

    mutex_lock(&probe_lock);

    for (i = 0; i < ARRAY_SIZE(fan_lo); i++) {
        lo[i] = read_reg(fan_lo[i]);
        hi[i] = read_reg(fan_hi[i]);
    }

    for (i = 0; i < ARRAY_SIZE(control_regs); i++)
        raw[i] = read_reg(control_regs[i]);

    mutex_unlock(&probe_lock);

    pos += sysfs_emit_at(buf, pos,
        "version=0.2.0\n"
        "mode=diagnostic_only\n"
        "register_map=unverified\n"
        "===== TACHOMETERS =====\n");

    for (i = 0; i < ARRAY_SIZE(fan_lo); i++) {
        pos += sysfs_emit_at(buf, pos,
            "fan%u_candidate: lo=0x%02x hi=0x%02x count=%u\n",
            i + 1, lo[i], hi[i],
            (unsigned int)(lo[i] | (hi[i] << 8)));
    }

    pos += sysfs_emit_at(buf, pos,
        "===== CONTROL REGISTERS =====\n");

    for (i = 0; i < ARRAY_SIZE(control_regs); i++) {
        pos += sysfs_emit_at(buf, pos,
            "reg_%02x=0x%02x (%u)\n",
            control_regs[i], raw[i], raw[i]);
    }

    return pos;
}

static struct kobj_attribute snapshot_attr = __ATTR(snapshot, 0400, snapshot_show, NULL);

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
    pr_info(DRV ": diagnostic only, ports reserved; no I/O until snapshot read\n");
    return 0;
release_ports:
    release_region(IDX, 2);
    return err;
}

static void __exit probe_exit(void)
{
    sysfs_remove_file(probe_kobj, &snapshot_attr.attr);
    kobject_put(probe_kobj);
    release_region(IDX, 2);
    pr_info(DRV ": unloaded\n");
}
module_init(probe_init);
module_exit(probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("HP 81B3 experimental IT8617 tachometer and PWM diagnostic");
MODULE_VERSION("0.2.0");
