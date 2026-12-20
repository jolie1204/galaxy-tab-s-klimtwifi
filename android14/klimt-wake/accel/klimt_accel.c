// SPDX-License-Identifier: GPL-2.0-only
/* SM-T700 R10 BMA255, Android legacy Samsung sensor input ABI. */
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/pm.h>
#include <linux/workqueue.h>
#include "klimt_accel.h"
#include "accel_protocol.h"

struct klimt_acc {
	struct klimt_acc_io io;
	struct input_dev *input;
	struct delayed_work poll;
	struct mutex lock;
	unsigned int delay_ns;
	bool ready, enabled, running, suspended;
};

static int klimt_acc_read(void *ctx, u8 reg)
{
	return i2c_smbus_read_byte_data(ctx, reg);
}

static int klimt_acc_write(void *ctx, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(ctx, reg, val);
}

static void klimt_acc_settle(void)
{
	usleep_range(2000, 3000);
}

static void klimt_acc_queue(struct klimt_acc *acc)
{
	unsigned int ms = DIV_ROUND_UP(acc->delay_ns, NSEC_PER_MSEC);

	queue_delayed_work(system_freezable_wq, &acc->poll, msecs_to_jiffies(ms));
}

/* Only this worker reads samples. Control operations drain it before I/O.
 * It must never take acc->lock because those operations synchronously cancel it.
 */
static void klimt_acc_poll(struct work_struct *work)
{
	struct klimt_acc *acc = container_of(to_delayed_work(work), struct klimt_acc, poll);
	struct i2c_client *client = acc->io.ctx;
	u8 frame[6];
	int xyz[3], rc;
	u64 ns;

	rc = i2c_smbus_read_i2c_block_data(client, 0x02, sizeof(frame), frame);
	rc = klimt_acc_unpack(frame, rc, xyz);
	if (!rc) {
		ns = ktime_get_boottime_ns();
		input_report_rel(acc->input, REL_X, xyz[0]);
		input_report_rel(acc->input, REL_Y, xyz[1]);
		input_report_rel(acc->input, REL_Z, xyz[2]);
		input_report_rel(acc->input, REL_DIAL, upper_32_bits(ns));
		input_report_rel(acc->input, REL_MISC, lower_32_bits(ns));
		input_sync(acc->input);
	} else if (rc != -EAGAIN) {
		dev_warn_ratelimited(&client->dev, "sample read failed (%d)\n", rc);
	}
	if (READ_ONCE(acc->running))
		klimt_acc_queue(acc);
}

static void klimt_acc_drain(struct klimt_acc *acc)
{
	lockdep_assert_held(&acc->lock);
	WRITE_ONCE(acc->running, false);
	cancel_delayed_work_sync(&acc->poll);
}

static int klimt_acc_start(struct klimt_acc *acc, unsigned int ns)
{
	int rc;

	lockdep_assert_held(&acc->lock);
	klimt_acc_drain(acc);
	rc = klimt_acc_config(&acc->io, true, ns);
	if (rc) {
		klimt_acc_config(&acc->io, false, ns);
		return rc;
	}
	acc->delay_ns = ns;
	WRITE_ONCE(acc->running, true);
	klimt_acc_queue(acc);
	return 0;
}

static int klimt_acc_stop(struct klimt_acc *acc)
{
	klimt_acc_drain(acc);
	return klimt_acc_config(&acc->io, false, acc->delay_ns);
}

static ssize_t enable_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);

	guard(mutex)(&acc->lock);
	return sysfs_emit(buf, "%u\n", acc->enabled);
}

static ssize_t enable_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);
	bool on;
	int rc = kstrtobool(buf, &on);

	if (rc)
		return rc;
	guard(mutex)(&acc->lock);
	if (!acc->ready)
		return -ENODEV;
	if (!acc->suspended) {
		if (on && !acc->running)
			rc = klimt_acc_start(acc, acc->delay_ns);
		else if (!on && acc->enabled)
			rc = klimt_acc_stop(acc);
	}
	if (rc)
		return rc;
	acc->enabled = on;
	return count;
}

static ssize_t poll_delay_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);

	guard(mutex)(&acc->lock);
	return sysfs_emit(buf, "%u\n", acc->delay_ns);
}

static ssize_t poll_delay_store(struct device *dev, struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);
	u64 ns;
	int rc = kstrtou64(buf, 10, &ns);

	if (rc || !ns)
		return -EINVAL;
	ns = clamp_t(u64, ns, KLIMT_ACC_MIN_NS, KLIMT_ACC_MAX_NS);
	guard(mutex)(&acc->lock);
	if (!acc->ready)
		return -ENODEV;
	if (acc->enabled && !acc->suspended) {
		if (!acc->running || acc->delay_ns != ns) {
			rc = klimt_acc_start(acc, ns);
			if (rc)
				return rc;
		}
	} else {
		acc->delay_ns = ns;
	}
	return count;
}

static DEVICE_ATTR(enable, 0660, enable_show, enable_store);
static DEVICE_ATTR(poll_delay, 0660, poll_delay_show, poll_delay_store);

static struct attribute *klimt_acc_attrs[] = {
	&dev_attr_enable.attr, &dev_attr_poll_delay.attr, NULL
};
ATTRIBUTE_GROUPS(klimt_acc);

static int klimt_acc_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct device_node *node;
	struct klimt_acc *acc;
	struct input_dev *input;
	int rc, i;

	if (client->adapter->nr != 3 || client->addr != 0x18 || client->flags ||
	    !of_device_is_compatible(dev->of_node, "bosch,bma255"))
		return -ENODEV;
	node = of_find_node_by_path("/soc/i2c@12c90000/accelerometer@18");
	if (!node)
		return -ENODEV;
	rc = dev->of_node == node && of_device_is_available(node) ? 0 : -ENODEV;
	of_node_put(node);
	if (rc)
		return rc;
	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_BYTE_DATA |
				     I2C_FUNC_SMBUS_READ_I2C_BLOCK))
		return -EOPNOTSUPP;

	acc = devm_kzalloc(dev, sizeof(*acc), GFP_KERNEL);
	if (!acc)
		return -ENOMEM;
	acc->io = (struct klimt_acc_io) {
		.ctx = client, .read = klimt_acc_read,
		.write = klimt_acc_write, .settle = klimt_acc_settle,
	};
	mutex_init(&acc->lock);
	INIT_DELAYED_WORK(&acc->poll, klimt_acc_poll);
	acc->delay_ns = 200 * NSEC_PER_MSEC;
	i2c_set_clientdata(client, acc);

	/* Require a live chip ID before any register write or input registration. */
	rc = klimt_acc_config(&acc->io, false, acc->delay_ns);
	if (rc)
		return dev_err_probe(dev, rc, "BMA255 identity or suspend failed\n");

	/* Matching the vendor parentless path gives /sys/devices/virtual/input. */
	input = input_allocate_device();
	if (!input)
		return -ENOMEM;
	acc->input = input;
	input->name = "accelerometer_sensor";
	input->id.bustype = BUS_I2C;
	input->dev.groups = klimt_acc_groups;
	input_set_drvdata(input, acc);
	input_set_capability(input, EV_REL, REL_X);
	input_set_capability(input, EV_REL, REL_Y);
	input_set_capability(input, EV_REL, REL_Z);
	input_set_capability(input, EV_REL, REL_DIAL);
	input_set_capability(input, EV_REL, REL_MISC);
	rc = input_register_device(input);
	if (rc) {
		input_free_device(input);
		return rc;
	}
	/* The exynos5420 sensor HAL runs in Android's system group (1000). */
	for (i = 0; klimt_acc_attrs[i]; i++) {
		rc = sysfs_file_change_owner(&input->dev.kobj, klimt_acc_attrs[i]->name,
					      GLOBAL_ROOT_UID, KGIDT_INIT(1000));
		if (rc) {
			input_unregister_device(input);
			return rc;
		}
	}
	guard(mutex)(&acc->lock);
	acc->ready = true;
	dev_info(dev, "BMA255 chip 0xfa, P4, accelerometer_sensor ready\n");
	return 0;
}

static int klimt_acc_suspend(struct device *dev)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);
	int rc;

	guard(mutex)(&acc->lock);
	if (!acc->enabled || acc->suspended) {
		acc->suspended = true;
		return 0;
	}
	rc = klimt_acc_stop(acc);
	if (rc) {
		klimt_acc_start(acc, acc->delay_ns);
		return rc;
	}
	acc->suspended = true;
	return 0;
}

static int klimt_acc_resume(struct device *dev)
{
	struct klimt_acc *acc = dev_get_drvdata(dev);

	guard(mutex)(&acc->lock);
	acc->suspended = false;
	if (acc->enabled)
		return klimt_acc_start(acc, acc->delay_ns);
	return klimt_acc_stop(acc);
}

static void klimt_acc_shutdown(struct i2c_client *client)
{
	struct klimt_acc *acc = i2c_get_clientdata(client);

	guard(mutex)(&acc->lock);
	acc->ready = false;
	if (!acc->suspended && klimt_acc_stop(acc))
		dev_warn(&client->dev, "suspend on shutdown failed\n");
}

static void klimt_acc_remove(struct i2c_client *client)
{
	struct klimt_acc *acc = i2c_get_clientdata(client);

	klimt_acc_shutdown(client);
	input_unregister_device(acc->input);
}

static DEFINE_SIMPLE_DEV_PM_OPS(klimt_acc_pm, klimt_acc_suspend, klimt_acc_resume);

static const struct of_device_id klimt_acc_match[] = {
	{ .compatible = "bosch,bma255" }, {}
};

static struct i2c_driver klimt_acc_driver = {
	.driver = {
		.name = "klimt-bma255",
		.of_match_table = klimt_acc_match,
		.pm = pm_sleep_ptr(&klimt_acc_pm),
	},
	.probe = klimt_acc_probe,
	.remove = klimt_acc_remove,
	.shutdown = klimt_acc_shutdown,
};

int klimt_accel_init(void)
{
	if (!of_device_is_compatible(of_root, "samsung,klimt-wifi"))
		return -ENODEV;
	return i2c_add_driver(&klimt_acc_driver);
}

void klimt_accel_exit(void)
{
	i2c_del_driver(&klimt_acc_driver);
}

#ifndef KLIMT_ACCEL_EMBEDDED
module_init(klimt_accel_init);
module_exit(klimt_accel_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SM-T700 BMA255 Samsung sensor HAL input");
#endif
