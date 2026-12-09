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
    u8 reg06_a, reg06_b;
    u8 reg4e_a, reg4e_b;

    mutex_lock(&probe_lock);

    reg06_a = read_reg(0x06);
    reg4e_a = read_reg(0x4e);

    reg06_b = read_reg(0x06);
    reg4e_b = read_reg(0x4e);

    mutex_unlock(&probe_lock);

    return sysfs_emit(buf,
        "version=0.2.2\n"
        "mode=bank_diagnostic_only\n"
        "reg_06_first=0x%02x\n"
        "reg_06_second=0x%02x\n"
        "reg_4e_first=0x%02x\n"
        "reg_4e_second=0x%02x\n"
        "bank_ite_candidate=%u\n"
        "bank_previous_candidate=%u\n"
        "registers_stable=%s\n",
        reg06_a, reg06_b,
        reg4e_a, reg4e_b,
        (reg06_b & 0x60) >> 5,
        reg4e_b & 0x07,
        (reg06_a == reg06_b &&
         reg4e_a == reg4e_b) ? "yes" : "no");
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
MODULE_DESCRIPTION("HP 81B3 IT8617 bank-aware tachometer and PWM diagnostic");
MODULE_VERSION("0.2.2");
