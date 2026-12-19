// SPDX-License-Identifier: GPL-2.0-only
/* Host-build candidate only. No driver binding, address scan or register writes. */
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include "sample.h"

static int read_regs(void *ctx, unsigned char reg, unsigned char *dst, int len)
{
	struct i2c_client *client = ctx;
	struct i2c_msg msgs[] = {
		{ .addr = client->addr, .len = 1, .buf = &reg },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = len, .buf = dst },
	};
	int rc = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));

	if (rc < 0)
		return rc;
	return rc == ARRAY_SIZE(msgs) ? len : -EIO;
}

struct target {
	struct device_node *node;
	struct i2c_client *client;
};

static int match_client(struct device *dev, void *ctx)
{
	struct i2c_client *client = i2c_verify_client(dev);
	struct target *target = ctx;

	if (!client || client->adapter->nr != 3 || client->addr != 0x18 ||
	    client->flags || dev->of_node != target->node ||
	    !of_device_is_compatible(dev->of_node, "bosch,bma255") ||
	    !of_device_is_available(dev->of_node))
		return 0;

	/* Defer I/O until i2c_for_each_dev has dropped the core mutex. */
	get_device(dev);
	target->client = client;
	return 1;
}

static int __init klimt_probe_init(void)
{
	struct target target = {};
	struct i2c_client *client;
	int xyz[3], rc = -EBUSY;

	if (!of_device_is_compatible(of_root, "samsung,klimt-wifi"))
		return -ENODEV;
	target.node = of_find_node_by_path("/soc/i2c@12c90000/accelerometer@18");
	if (!target.node)
		return -ENODEV;
	i2c_for_each_dev(&target, match_client);
	of_node_put(target.node);
	client = target.client;
	if (!client)
		return -ENODEV;
	if (!device_trylock(&client->dev))
		goto out;

	if (!device_is_registered(&client->dev) || client->dev.driver)
		goto unlock;
	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
		rc = -EOPNOTSUPP;
		goto unlock;
	}
	rc = sample_p4(client, read_regs, xyz);
	if (!rc)
		pr_info("klimt_accel_probe: P4 counts (1024/g) %d %d %d\n",
			xyz[0], xyz[1], xyz[2]);
unlock:
	device_unlock(&client->dev);
out:
	put_device(&client->dev);
	return rc;
}

static void __exit klimt_probe_exit(void)
{
}

module_init(klimt_probe_init);
module_exit(klimt_probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SM-T700 one-shot BMA255 diagnostic");
