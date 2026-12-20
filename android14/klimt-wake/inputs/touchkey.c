// SPDX-License-Identifier: GPL-2.0-only
/* SM-T700 Cypress 09/03. No mode, firmware or LED writes. */
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>
#include "touchkey.h"

struct klimt_panel {
	struct i2c_client *client;
	struct regulator *vcc;
	struct input_dev *input;
	unsigned int held;
	bool dual, paused;
};

static int read_identity(struct klimt_panel *p)
{
	u8 b[3], flag;
	int ret;

	ret = i2c_smbus_read_i2c_block_data(p->client, 0, sizeof(b), b);
	if (ret != sizeof(b) || b[1] != 9 || b[2] != 3)
		return ret < 0 ? ret : -ENODEV;
	ret = i2c_smbus_read_i2c_block_data(p->client, 0x1b, 1, &flag);
	if (ret != 1 || flag > 1)
		return ret < 0 ? ret : -EPROTO;
	p->dual = flag;
	return 0;
}

static int detect_panel(struct klimt_panel *p)
{
	int ret, attempt;

	for (attempt = 0; attempt < 4; attempt++) {
		ret = read_identity(p);
		if (!ret)
			return 0;
		if (attempt < 3)
			msleep(80);
	}
	return ret;
}

static void report_keys(struct klimt_panel *p, unsigned int mask)
{
	input_report_key(p->input, KEY_APPSELECT, mask & 1);
	input_report_key(p->input, KEY_BACK, !!(mask & 2));
	input_sync(p->input);
	p->held = mask;
}

static irqreturn_t panel_irq(int irq, void *arg)
{
	struct klimt_panel *p = arg;
	u8 b[3];
	int ret, mask = -1;

	ret = i2c_smbus_read_i2c_block_data(p->client, 0, sizeof(b), b);
	if (ret == sizeof(b) && b[1] == 9 && b[2] == 3)
		mask = klimt_keys(p->dual, b[0], p->held);
	if (mask < 0)
		dev_warn_ratelimited(&p->client->dev, "invalid touchkey report\n");
	report_keys(p, mask < 0 ? 0 : mask);
	return IRQ_HANDLED;
}

static void panel_off(void *data)
{
	regulator_disable(data);
}

static int panel_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct klimt_panel *p;
	int ret;

	if (!of_machine_is_compatible("samsung,klimt-wifi") ||
	    client->addr != 0x20 || client->irq <= 0 ||
	    !of_device_is_compatible(dev->of_node, "samsung,klimt-touchkey"))
		return -ENODEV;
	p = devm_kzalloc(dev, sizeof(*p), GFP_KERNEL);
	if (!p)
		return -ENOMEM;
	p->client = client;
	i2c_set_clientdata(client, p);
	p->vcc = devm_regulator_get(dev, "vcc");
	if (IS_ERR(p->vcc))
		return PTR_ERR(p->vcc);
	ret = regulator_enable(p->vcc);
	if (ret)
		return ret;
	ret = devm_add_action_or_reset(dev, panel_off, p->vcc);
	if (ret)
		return ret;
	msleep(200);
	ret = detect_panel(p);
	if (ret)
		return dev_err_probe(dev, ret, "09/03 panel or mode unavailable\n");
	p->input = devm_input_allocate_device(dev);
	if (!p->input)
		return -ENOMEM;
	p->input->name = "klimt-touchkey";
	p->input->id.bustype = BUS_I2C;
	input_set_capability(p->input, EV_KEY, KEY_APPSELECT);
	input_set_capability(p->input, EV_KEY, KEY_BACK);
	ret = input_register_device(p->input);
	if (ret)
		return ret;
	ret = devm_request_threaded_irq(dev, client->irq, NULL, panel_irq,
					IRQF_ONESHOT, "klimt-touchkey", p);
	if (!ret)
		dev_info(dev, "09/03 touchkey ready dual=%u\n", p->dual);
	return ret;
}

static int panel_suspend(struct device *dev)
{
	struct klimt_panel *p = dev_get_drvdata(dev);

	if (!p->paused) {
		disable_irq(p->client->irq);
		p->paused = true;
	}
	report_keys(p, 0);
	return 0;
}

static int panel_resume(struct device *dev)
{
	struct klimt_panel *p = dev_get_drvdata(dev);
	int ret = detect_panel(p);

	if (ret)
		dev_err(dev, "touchkey resume failed %d\n", ret);
	else if (p->paused) {
		p->paused = false;
		enable_irq(p->client->irq);
	}
	return ret;
}

static DEFINE_SIMPLE_DEV_PM_OPS(panel_pm, panel_suspend, panel_resume);

static const struct of_device_id panel_ids[] = {
	{ .compatible = "samsung,klimt-touchkey" }, {}
};

struct i2c_driver klimt_panel_driver = {
	.driver = {
		.name = "klimt-touchkey",
		.of_match_table = panel_ids,
		.pm = pm_sleep_ptr(&panel_pm),
	},
	.probe = panel_probe,
};
