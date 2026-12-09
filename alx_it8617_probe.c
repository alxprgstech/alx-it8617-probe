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
#include <linux/workqueue.h>
#include <linux/jiffies.h>

#define DRV "alx_it8617_probe"
#define IDX 0x0a35
#define DAT 0x0a36
static struct kobject *probe_kobj;
static DEFINE_MUTEX(probe_lock);

/* Register selection is an I/O write, not a write of register contents. */

#define WATCHDOG_MS       100
#define HEARTBEAT_MS      600
#define TEST_MS          1500
#define START_MAX_MC    55000
#define ABORT_TEMP_MC   60000

static bool bench_only;
static bool active;
static bool sensor_valid;
static int temperature_mc;
static unsigned long heartbeat;
static unsigned long deadline;

static u8 sim_ctrl = 0x90;
static u8 sim_duty = 0x50;

static const char *result = "not_started";

module_param(bench_only, bool, 0400);
MODULE_PARM_DESC(bench_only, "Enable simulation interface only");

static void watchdog_fn(struct work_struct *work);
static DECLARE_DELAYED_WORK(watchdog_work, watchdog_fn);

static void finish_locked(const char *reason)
{
    if (!active)
        return;

    sim_ctrl = 0x90;
    sim_duty = 0x50;
    active = false;
    result = reason;

    pr_info(DRV ": simulation restored: reason=%s\n",
            reason);
}

static void check_locked(void)
{
    if (!active)
        return;

    if (!sensor_valid) {
        finish_locked("sensor_error");
    } else if (temperature_mc >= ABORT_TEMP_MC) {
        finish_locked("overtemperature");
    } else if (time_after_eq(jiffies,
               heartbeat + msecs_to_jiffies(HEARTBEAT_MS))) {
        finish_locked("heartbeat_timeout");
    } else if (sim_ctrl != 0x10 || sim_duty != 0xff) {
        finish_locked("firmware_interference");
    } else if (time_after_eq(jiffies, deadline)) {
        finish_locked("completed");
    }
}

static void watchdog_fn(struct work_struct *work)
{
    mutex_lock(&probe_lock);

    check_locked();

    if (active)
        schedule_delayed_work(
            &watchdog_work,
            msecs_to_jiffies(WATCHDOG_MS));

    mutex_unlock(&probe_lock);
}

static void simulation_shutdown(void)
{
    mutex_lock(&probe_lock);
    finish_locked("module_unload");
    mutex_unlock(&probe_lock);

    cancel_delayed_work_sync(&watchdog_work);
}

static ssize_t snapshot_show(struct kobject *kobj,
                             struct kobj_attribute *attr,
                             char *buf)
{
    ssize_t ret;

    mutex_lock(&probe_lock);

    ret = sysfs_emit(buf,
        "version=0.3.1\n"
        "mode=simulation_only\n"
        "hardware_writes=disabled\n"
        "bench_enabled=%s\n"
        "active=%s\n"
        "sensor_valid=%s\n"
        "temperature_mC=%d\n"
        "sim_ctrl=0x%02x\n"
        "sim_duty=0x%02x\n"
        "result=%s\n",
        bench_only ? "yes" : "no",
        active ? "yes" : "no",
        sensor_valid ? "yes" : "no",
        temperature_mc,
        sim_ctrl, sim_duty,
        result);

    mutex_unlock(&probe_lock);
    return ret;
}

static ssize_t test_store(struct kobject *kobj,
                          struct kobj_attribute *attr,
                          const char *buf, size_t count)
{
    ssize_t ret = count;
    int temp;

    if (!bench_only)
        return -EPERM;

    mutex_lock(&probe_lock);

    check_locked();

    if (!strncmp(buf, "temp ", 5)) {
        if (kstrtoint(buf + 5, 10, &temp) ||
            temp < 0 || temp > 125000) {
            sensor_valid = false;
            finish_locked("sensor_error");
            ret = -EINVAL;
            goto out;
        }

        temperature_mc = temp;
        sensor_valid = true;
        heartbeat = jiffies;

        check_locked();

    } else if (sysfs_streq(buf, "start_simulation")) {

        if (active) {
            ret = -EBUSY;
            goto out;
        }

        if (!sensor_valid ||
            temperature_mc > START_MAX_MC ||
            time_after_eq(jiffies,
                heartbeat + msecs_to_jiffies(HEARTBEAT_MS))) {
            ret = -EAGAIN;
            goto out;
        }

        sim_ctrl = 0x10;
        sim_duty = 0xff;
        active = true;
        result = "running";

        deadline = jiffies + msecs_to_jiffies(TEST_MS);

        mod_delayed_work(
            system_wq,
            &watchdog_work,
            msecs_to_jiffies(WATCHDOG_MS));

        pr_info(DRV ": simulation started\n");

    } else if (sysfs_streq(buf, "abort")) {

        finish_locked("manual_abort");

    } else if (sysfs_streq(buf, "sensor_error")) {

        sensor_valid = false;
        finish_locked("sensor_error");

    } else if (sysfs_streq(buf, "simulate_firmware_change")) {

        if (!active) {
            ret = -EINVAL;
            goto out;
        }

        sim_ctrl = 0x91;

    } else {
        ret = -EINVAL;
    }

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
    simulation_shutdown();
    kobject_put(probe_kobj);
    release_region(IDX, 2);
    pr_info(DRV ": unloaded\n");
}
module_init(probe_init);
module_exit(probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("ALX IT8617 watchdog simulation");
MODULE_VERSION("0.3.1");
