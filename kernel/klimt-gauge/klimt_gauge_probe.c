// SPDX-License-Identifier: GPL-2.0-only
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c-algo-bit.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/slab.h>
#include "current.h"

static char result[104] = "NOT_PROBED";
static atomic_t started = ATOMIC_INIT(0);
module_param_string(result, result, sizeof(result), 0444);

struct gauge_bus {
	struct gpio_desc *sda;
	struct gpio_desc *scl;
};

static void set_sda(void *data, int level)
{
	struct gauge_bus *bus = data;
	gpiod_set_value_cansleep(bus->sda, level);
}

static void set_scl(void *data, int level)
{
	struct gauge_bus *bus = data;
	gpiod_set_value_cansleep(bus->scl, level);
}

static int get_sda(void *data)
{
	struct gauge_bus *bus = data;
	return gpiod_get_value_cansleep(bus->sda);
}

static int get_scl(void *data)
{
	struct gauge_bus *bus = data;
	return gpiod_get_value_cansleep(bus->scl);
}

enum {
	GAUGE_STATUS = 0x00,
	GAUGE_REPSOC = 0x06,
	GAUGE_VCELL = 0x09,
	GAUGE_CURRENT = 0x0a,
	GAUGE_AVG_CURRENT = 0x0b,
	GAUGE_VERSION = 0x21,
	GAUGE_POR = BIT(1),
	GAUGE_BATTERY_ABSENT = BIT(3),
};

static int read_gauge(struct i2c_adapter *adapter, u8 reg, u16 *word)
{
	union i2c_smbus_data value;
	int ret = i2c_smbus_xfer(adapter, 0x36, 0, I2C_SMBUS_READ,
				reg, I2C_SMBUS_WORD_DATA, &value);

	if (!ret)
		*word = value.word;
	return ret;
}

static int flow_status(struct i2c_adapter *adapter)
{
	u16 instant, average;
	int direction;

	if (read_gauge(adapter, GAUGE_CURRENT, &instant) ||
	    read_gauge(adapter, GAUGE_AVG_CURRENT, &average))
		return POWER_SUPPLY_STATUS_UNKNOWN;
	direction = klimt_flow(klimt_current_ua(instant),
			       klimt_current_ua(average));
	if (direction > 0)
		return POWER_SUPPLY_STATUS_CHARGING;
	if (direction < 0)
		return POWER_SUPPLY_STATUS_DISCHARGING;
	return POWER_SUPPLY_STATUS_UNKNOWN;
}

static int read_actual(struct i2c_adapter *adapter,
		       enum power_supply_property property,
		       union power_supply_propval *value)
{
	u16 status, word;
	u8 reg;
	int ret;

	ret = read_gauge(adapter, GAUGE_STATUS, &status);
	if (property == POWER_SUPPLY_PROP_STATUS) {
		if (ret || (status & (GAUGE_BATTERY_ABSENT | GAUGE_POR)))
			value->intval = POWER_SUPPLY_STATUS_UNKNOWN;
		else
			value->intval = flow_status(adapter);
		return 0;
	}
	if (ret)
		return ret;
	if (property == POWER_SUPPLY_PROP_PRESENT) {
		value->intval = !(status & GAUGE_BATTERY_ABSENT);
		return 0;
	}
	if (status & GAUGE_BATTERY_ABSENT)
		return -ENODATA;
	if (status & GAUGE_POR)
		return -EAGAIN;
	switch (property) {
	case POWER_SUPPLY_PROP_CURRENT_NOW:
	case POWER_SUPPLY_PROP_CURRENT_AVG:
		reg = property == POWER_SUPPLY_PROP_CURRENT_NOW ?
			GAUGE_CURRENT : GAUGE_AVG_CURRENT;
		ret = read_gauge(adapter, reg, &word);
		if (ret)
			return ret;
		value->intval = klimt_current_ua(word);
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY:
		reg = GAUGE_REPSOC;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		reg = GAUGE_VCELL;
		break;
	default:
		return -EINVAL;
	}
	ret = read_gauge(adapter, reg, &word);
	if (ret)
		return ret;
	if (property == POWER_SUPPLY_PROP_CAPACITY) {
		if ((word >> 8) > 100)
			return -ERANGE;
		value->intval = word >> 8;
	} else {
		if (word == 0 || word == U16_MAX)
			return -ERANGE;
		value->intval = word * 625 / 8;
	}
	return 0;
}

static int battery_get_property(struct power_supply *supply,
			       enum power_supply_property property,
			       union power_supply_propval *value)
{
	return read_actual(power_supply_get_drvdata(supply), property, value);
}

static enum power_supply_property battery_properties[] = {
	POWER_SUPPLY_PROP_STATUS, POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_CAPACITY, POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_CURRENT_NOW, POWER_SUPPLY_PROP_CURRENT_AVG,
};

static const struct power_supply_desc battery_desc = {
	.name = "battery",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = battery_properties,
	.num_properties = ARRAY_SIZE(battery_properties),
	.get_property = battery_get_property,
};

static void release_adapter(void *data)
{
	i2c_del_adapter(data);
}

static int gauge_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct gauge_bus *bus;
	struct i2c_algo_bit_data *bit;
	struct i2c_adapter *adapter;
	struct power_supply *supply;
	struct power_supply_config config = {};
	union power_supply_propval present, capacity, voltage;
	u16 version;
	int sda, scl, ret;

	if (!dev->of_node || !of_node_name_eq(dev->of_node, "battery") ||
	    of_get_available_child_count(dev->of_node))
		return -EINVAL;
	if (atomic_xchg(&started, 1))
		return -EBUSY;
	bus = devm_kzalloc(dev, sizeof(*bus), GFP_KERNEL);
	bit = devm_kzalloc(dev, sizeof(*bit), GFP_KERNEL);
	adapter = devm_kzalloc(dev, sizeof(*adapter), GFP_KERNEL);
	if (!bus || !bit || !adapter) {
		strscpy(result, "ADAPTER_NO_MEMORY", sizeof(result));
		return -ENOMEM;
	}
	bus->sda = devm_gpiod_get(dev, "sda", GPIOD_OUT_HIGH_OPEN_DRAIN);
	if (IS_ERR(bus->sda)) {
		snprintf(result, sizeof(result), "SDA_ERR=%ld", PTR_ERR(bus->sda));
		return PTR_ERR(bus->sda);
	}
	bus->scl = devm_gpiod_get(dev, "scl", GPIOD_OUT_HIGH_OPEN_DRAIN);
	if (IS_ERR(bus->scl)) {
		snprintf(result, sizeof(result), "SCL_ERR=%ld", PTR_ERR(bus->scl));
		return PTR_ERR(bus->scl);
	}
	ret = gpiod_direction_input(bus->sda);
	if (!ret)
		ret = gpiod_direction_input(bus->scl);
	if (ret) {
		snprintf(result, sizeof(result), "GPIO_RELEASE_ERR=%d", ret);
		return ret;
	}
	usleep_range(2000, 3000);
	sda = get_sda(bus);
	scl = get_scl(bus);
	if (sda != 1 || scl != 1 || get_sda(bus) != 1 || get_scl(bus) != 1) {
		snprintf(result, sizeof(result), "IDLE_REJECT sda=%d scl=%d", sda, scl);
		return 0;
	}
	dev_info(dev, "GAUGE_ID open-drain idle sda=1 scl=1, class=0\n");
	strscpy(adapter->name, "klimt-fuel-gauge-identification", sizeof(adapter->name));
	adapter->owner = THIS_MODULE;
	bit->data = bus;
	bit->setsda = set_sda;
	bit->setscl = set_scl;
	bit->getsda = get_sda;
	bit->getscl = get_scl;
	bit->udelay = 10;
	bit->timeout = msecs_to_jiffies(50);
	adapter->algo_data = bit;
	adapter->class = 0;
	adapter->dev.parent = dev;
	/* Leave adapter.dev.of_node unset so registration creates no DT clients. */
	ret = i2c_bit_add_bus(adapter);
	if (ret) {
		snprintf(result, sizeof(result), "ADAPTER_ERR=%d", ret);
		return ret;
	}
	/* The bit algorithm sets its default retry count at registration. Use one read. */
	adapter->retries = 0;
	ret = devm_add_action_or_reset(dev, release_adapter, adapter);
	if (ret) {
		snprintf(result, sizeof(result), "ADAPTER_LIFETIME_ERR=%d", ret);
		return ret;
	}
	ret = read_gauge(adapter, GAUGE_VERSION, &version);
	if (ret || version != 0x00ac) {
		snprintf(result, sizeof(result), "VERSION_REJECT rc=%d", ret);
		return ret ?: -ENODEV;
	}
	ret = read_actual(adapter, POWER_SUPPLY_PROP_PRESENT, &present);
	if (!ret && !present.intval)
		ret = -ENODATA;
	if (!ret)
		ret = read_actual(adapter, POWER_SUPPLY_PROP_CAPACITY, &capacity);
	if (!ret)
		ret = read_actual(adapter, POWER_SUPPLY_PROP_VOLTAGE_NOW, &voltage);
	if (ret) {
		snprintf(result, sizeof(result), "RAW_SAMPLE_ERR=%d", ret);
		return ret;
	}
	config.drv_data = adapter;
	supply = devm_power_supply_register(dev, &battery_desc, &config);
	if (IS_ERR(supply)) {
		snprintf(result, sizeof(result), "SUPPLY_ERR=%ld", PTR_ERR(supply));
		return PTR_ERR(supply);
	}
	snprintf(result, sizeof(result), "REGISTERED present=%d capacity=%d voltage_uv=%d current=read-only",
		 present.intval, capacity.intval, voltage.intval);
	dev_info(dev, "GAUGE_HEALTH %s\n", result);
	return 0;
}

static const struct of_device_id gauge_match[] = {
	{ .compatible = "samsung,klimt-max17050-readonly" },
	{ }
};
MODULE_DEVICE_TABLE(of, gauge_match);

static struct platform_driver gauge_driver = {
	.probe = gauge_probe,
	.driver = {
		.name = "klimt-fuel-gauge-probe",
		.of_match_table = gauge_match,
	},
};
module_platform_driver(gauge_driver);
MODULE_LICENSE("GPL");
