// SPDX-License-Identifier: GPL-2.0-only
/*
 * Embedded controller driver for the Lenovo IdeaPad 5 2-in-1 14Q8X9 (83GH).
 *
 * Exposes fan speed and temperatures through hwmon, keyboard backlight as an
 * LED class device (with hardware-changed notifications on Fn+Space and an
 * 'auto' sysfs attribute), enables the EC's host mode so the Fn layer and
 * posture-to-GPIO95 relay work, and reports EC-only hotkeys via an input
 * device.
 *
 * The controller sits at 0x76 on i2c5 with an edge-falling interrupt on TLMM
 * GPIO 66. Register map (SMBus):
 *
 *   0x00  1 byte, pending event queue (reading pops one event; 0x04 = key).
 *   0x01  1 byte, host flags. Bit 0 is host mode; bits 1 and 2 are standby
 *         flags left untouched by this driver.
 *   0x04  1 byte, latest key sub-event.
 *   0x07  1 byte, fan mode (0x11 quiet, 0x14 balanced, 0x15 performance).
 *   0x08  1 byte, keyboard backlight: low nibble = kind (3 = off/low/high/auto),
 *         high nibble = state (0 off, 1 low, 2 high, 3 auto).
 *   0x0c  8 bytes, temperatures in degrees Celsius (bytes 0..4 = TZ39..TZ43).
 *   0xb9  2 bytes, little-endian fan 1 speed in RPM.
 *
 * Based on ideapad-83gh-ec.c by Elian Doran.
 */

#include <linux/bitmap.h>
#include <linux/bits.h>
#include <linux/cleanup.h>
#include <linux/err.h>
#include <linux/hwmon.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/leds.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm.h>
#include <linux/pm_wakeup.h>
#include <linux/workqueue.h>

#define EC_REG_EVENT		0x00
#define EC_EVENT_KEY		0x04
#define EC_REG_HOST		0x01
#define EC_HOST_MODE		BIT(0)
#define EC_REG_SUBEVENT		0x04
#define EC_SUBEVENT_KBD_LIGHT	0x86
#define EC_REG_FAN_MODE		0x07
#define EC_FAN_MODE_PERFORMANCE	0x15
#define EC_REG_KBD_LIGHT	0x08
#define EC_REG_TEMPS		0x0c
#define EC_TEMPS_LEN		8
#define EC_REG_FAN1		0xb9

/* Controller event queue holds 16 entries; cap drain at 32. */
#define EC_EVENTS_MAX		32

#define EC_KBD_KIND_MASK	0x0f
#define EC_KBD_LEVEL_SHIFT	4
#define EC_KBD_LEVEL_HIGH	2
#define EC_KBD_LEVEL_AUTO	3
#define EC_KBD_KIND_AUTO	3

static const struct {
	u8 offset;
	const char *label;
} ideapad_ec_temps[] = {
	{ 0, "tz39" },	/* CPU / GPU */
	{ 1, "tz40" },	/* Wi-Fi */
	{ 2, "tz41" },	/* PMBM */
	{ 3, "tz42" },	/* GPU */
	{ 4, "tz43" },	/* GPU */
};

static int ideapad_ec_read(struct device *dev, enum hwmon_sensor_types type,
			   u32 attr, int channel, long *val)
{
	struct i2c_client *client = dev_get_drvdata(dev);
	u8 buf[EC_TEMPS_LEN];
	int ret;

	switch (type) {
	case hwmon_fan:
		ret = i2c_smbus_read_word_data(client, EC_REG_FAN1);
		if (ret < 0)
			return ret;
		*val = ret;
		return 0;
	case hwmon_temp:
		ret = i2c_smbus_read_i2c_block_data(client, EC_REG_TEMPS,
						    EC_TEMPS_LEN, buf);
		if (ret < 0)
			return ret;
		if (ret != EC_TEMPS_LEN)
			return -EIO;
		*val = buf[ideapad_ec_temps[channel].offset] * 1000L;
		return 0;
	default:
		return -EOPNOTSUPP;
	}
}

static int ideapad_ec_read_string(struct device *dev,
				  enum hwmon_sensor_types type,
				  u32 attr, int channel, const char **str)
{
	if (type != hwmon_temp || attr != hwmon_temp_label)
		return -EOPNOTSUPP;

	*str = ideapad_ec_temps[channel].label;
	return 0;
}

static umode_t ideapad_ec_is_visible(const void *data,
				     enum hwmon_sensor_types type,
				     u32 attr, int channel)
{
	return 0444;
}

static const struct hwmon_channel_info * const ideapad_ec_info[] = {
	HWMON_CHANNEL_INFO(fan, HWMON_F_INPUT),
	HWMON_CHANNEL_INFO(temp,
			   HWMON_T_INPUT | HWMON_T_LABEL,
			   HWMON_T_INPUT | HWMON_T_LABEL,
			   HWMON_T_INPUT | HWMON_T_LABEL,
			   HWMON_T_INPUT | HWMON_T_LABEL,
			   HWMON_T_INPUT | HWMON_T_LABEL),
	NULL
};

static const struct hwmon_ops ideapad_ec_hwmon_ops = {
	.is_visible = ideapad_ec_is_visible,
	.read = ideapad_ec_read,
	.read_string = ideapad_ec_read_string,
};

static const struct hwmon_chip_info ideapad_ec_chip_info = {
	.ops = &ideapad_ec_hwmon_ops,
	.info = ideapad_ec_info,
};

struct ideapad_ec_kbd {
	struct led_classdev led;
	struct i2c_client *client;
};

struct ideapad_ec {
	struct i2c_client *client;
	struct ideapad_ec_kbd *kbd;	/* NULL if backlight is not registered */
	struct input_dev *input;	/* NULL without an interrupt */
	struct mutex events_lock;	/* serializes event queue reads */
	int saved_kbd_level;
	int saved_fan_mode;
};

#define to_kbd(cdev) container_of(cdev, struct ideapad_ec_kbd, led)

static int ideapad_ec_kbd_write(struct ideapad_ec_kbd *kbd, u8 level)
{
	return i2c_smbus_write_byte_data(kbd->client, EC_REG_KBD_LIGHT,
					 (level << EC_KBD_LEVEL_SHIFT) |
					 EC_KBD_KIND_AUTO);
}

static int ideapad_ec_kbd_level(struct ideapad_ec_kbd *kbd)
{
	int ret = i2c_smbus_read_byte_data(kbd->client, EC_REG_KBD_LIGHT);

	return ret < 0 ? ret : ret >> EC_KBD_LEVEL_SHIFT;
}

static int ideapad_ec_kbd_set(struct led_classdev *led,
			      enum led_brightness brightness)
{
	return ideapad_ec_kbd_write(to_kbd(led), brightness);
}

/* Auto has no brightness of its own; it reads as off. */
static enum led_brightness ideapad_ec_kbd_get(struct led_classdev *led)
{
	int level = ideapad_ec_kbd_level(to_kbd(led));

	return level < 0 || level > EC_KBD_LEVEL_HIGH ? LED_OFF : level;
}

static ssize_t kbd_auto_show(struct device *dev, struct device_attribute *attr,
			     char *buf)
{
	struct led_classdev *led = dev_get_drvdata(dev);
	int level = ideapad_ec_kbd_level(to_kbd(led));

	if (level < 0)
		return level;

	return sysfs_emit(buf, "%d\n", level == EC_KBD_LEVEL_AUTO);
}

static ssize_t kbd_auto_store(struct device *dev, struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct led_classdev *led = dev_get_drvdata(dev);
	bool on;
	int ret;

	ret = kstrtobool(buf, &on);
	if (ret)
		return ret;

	ret = ideapad_ec_kbd_write(to_kbd(led),
				   on ? EC_KBD_LEVEL_AUTO : led->brightness);
	return ret ? ret : count;
}

/* Not DEVICE_ATTR_RW(auto): the kernel defines auto as a macro. */
static struct device_attribute dev_attr_kbd_auto = {
	.attr = { .name = "auto", .mode = 0644 },
	.show = kbd_auto_show,
	.store = kbd_auto_store,
};

static struct attribute *ideapad_ec_kbd_attrs[] = {
	&dev_attr_kbd_auto.attr,
	NULL
};
ATTRIBUTE_GROUPS(ideapad_ec_kbd);

static int ideapad_ec_kbd_probe(struct ideapad_ec *ec)
{
	struct i2c_client *client = ec->client;
	struct ideapad_ec_kbd *kbd;
	int ret;

	ret = i2c_smbus_read_byte_data(client, EC_REG_KBD_LIGHT);
	if (ret < 0)
		return ret;
	if ((ret & EC_KBD_KIND_MASK) != EC_KBD_KIND_AUTO) {
		dev_info(&client->dev,
			 "unknown keyboard backlight register value %#x, not registered\n",
			 ret);
		return 0;
	}

	kbd = devm_kzalloc(&client->dev, sizeof(*kbd), GFP_KERNEL);
	if (!kbd)
		return -ENOMEM;

	kbd->client = client;
	kbd->led.name = "ideapad::kbd_backlight";
	kbd->led.max_brightness = EC_KBD_LEVEL_HIGH;
	kbd->led.brightness_set_blocking = ideapad_ec_kbd_set;
	kbd->led.brightness_get = ideapad_ec_kbd_get;
	kbd->led.groups = ideapad_ec_kbd_groups;
	if (IS_ENABLED(CONFIG_LEDS_BRIGHTNESS_HW_CHANGED))
		kbd->led.flags |= LED_BRIGHT_HW_CHANGED;

	ret = devm_led_classdev_register(&client->dev, &kbd->led);
	if (ret)
		return ret;

	ec->kbd = kbd;
	return 0;
}

static int ideapad_ec_host_mode(struct i2c_client *client, bool on)
{
	int ret = i2c_smbus_read_byte_data(client, EC_REG_HOST);

	if (ret < 0)
		return ret;

	ret = on ? ret | EC_HOST_MODE : ret & ~EC_HOST_MODE;
	return i2c_smbus_write_byte_data(client, EC_REG_HOST, ret);
}

static int ideapad_ec_host_enter(struct i2c_client *client, u8 fan_mode)
{
	int ret = ideapad_ec_host_mode(client, true);

	if (ret)
		return ret;

	return i2c_smbus_write_byte_data(client, EC_REG_FAN_MODE, fan_mode);
}

static void ideapad_ec_host_leave(struct i2c_client *client)
{
	int ret = ideapad_ec_host_mode(client, false);

	if (ret)
		dev_warn(&client->dev, "leaving host mode failed: %d\n", ret);
}

static const struct {
	u8 subevent;
	unsigned int key;
} ideapad_ec_keys[] = {
	{ 0x70, KEY_FAVORITES },	/* star key */
	{ 0x84, KEY_MICMUTE },
	{ 0x85, KEY_RFKILL },		/* airplane mode */
};

static void ideapad_ec_subevent(struct ideapad_ec *ec, u8 subevent)
{
	unsigned int i;

	if (subevent == EC_SUBEVENT_KBD_LIGHT) {
		if (ec->kbd) {
			struct led_classdev *led = &ec->kbd->led;

			led_classdev_notify_brightness_hw_changed(led,
								  ideapad_ec_kbd_get(led));
		}
		return;
	}

	for (i = 0; i < ARRAY_SIZE(ideapad_ec_keys); i++) {
		if (ideapad_ec_keys[i].subevent != subevent)
			continue;
		input_report_key(ec->input, ideapad_ec_keys[i].key, 1);
		input_sync(ec->input);
		input_report_key(ec->input, ideapad_ec_keys[i].key, 0);
		input_sync(ec->input);
		return;
	}

	dev_dbg(&ec->client->dev, "key event %#x ignored\n", subevent);
}

static void ideapad_ec_drain(struct ideapad_ec *ec, bool report)
{
	struct i2c_client *client = ec->client;
	DECLARE_BITMAP(seen, 256) = { };
	unsigned int i;
	int event, subevent;

	guard(mutex)(&ec->events_lock);

	for (i = 0; i < EC_EVENTS_MAX; i++) {
		event = i2c_smbus_read_byte_data(client, EC_REG_EVENT);
		if (event <= 0)
			return;
		if (event != EC_EVENT_KEY) {
			dev_dbg(&client->dev, "event %#x ignored\n", event);
			continue;
		}
		subevent = i2c_smbus_read_byte_data(client, EC_REG_SUBEVENT);
		if (subevent < 0)
			return;
		if (report && !test_and_set_bit(subevent, seen))
			ideapad_ec_subevent(ec, subevent);
	}
}

static irqreturn_t ideapad_ec_irq(int irq, void *data)
{
	ideapad_ec_drain(data, true);
	return IRQ_HANDLED;
}

static int ideapad_ec_events_probe(struct ideapad_ec *ec)
{
	struct i2c_client *client = ec->client;
	struct input_dev *input;
	unsigned int i;
	int ret;

	input = devm_input_allocate_device(&client->dev);
	if (!input)
		return -ENOMEM;

	input->name = "IdeaPad 5 2-in-1 extra keys";
	input->phys = "lenovo-ideapad-5-2in1-ec/input0";
	input->id.bustype = BUS_I2C;
	for (i = 0; i < ARRAY_SIZE(ideapad_ec_keys); i++)
		input_set_capability(input, EV_KEY, ideapad_ec_keys[i].key);

	ret = input_register_device(input);
	if (ret)
		return ret;

	ec->input = input;

	return devm_request_threaded_irq(&client->dev, client->irq, NULL,
					 ideapad_ec_irq, IRQF_ONESHOT,
					 "lenovo-ideapad-5-2in1-ec", ec);
}

static int ideapad_ec_suspend(struct device *dev)
{
	struct ideapad_ec *ec = dev_get_drvdata(dev);

	/* Keep event reads from racing the I2C controller's system sleep. */
	if (ec->input)
		disable_irq(ec->client->irq);

	if (ec->kbd) {
		flush_work(&ec->kbd->led.set_brightness_work);
		ec->saved_kbd_level = ideapad_ec_kbd_level(ec->kbd);
		led_classdev_suspend(&ec->kbd->led);
	}

	ec->saved_fan_mode = i2c_smbus_read_byte_data(ec->client,
						      EC_REG_FAN_MODE);
	return 0;
}

static int ideapad_ec_resume(struct device *dev)
{
	struct ideapad_ec *ec = dev_get_drvdata(dev);
	u8 fan_mode = ec->saved_fan_mode > 0 ? ec->saved_fan_mode
					     : EC_FAN_MODE_PERFORMANCE;
	int ret;

	ret = ideapad_ec_host_enter(ec->client, fan_mode);
	if (ret)
		dev_warn(dev, "restoring host mode on resume failed: %d\n", ret);

	if (ec->kbd) {
		led_classdev_resume(&ec->kbd->led);
		if (ec->saved_kbd_level >= 0) {
			if (ideapad_ec_kbd_write(ec->kbd, ec->saved_kbd_level))
				dev_warn(dev, "restoring keyboard backlight failed\n");
			else if (ec->saved_kbd_level <= EC_KBD_LEVEL_HIGH)
				ec->kbd->led.brightness = ec->saved_kbd_level;
		}
	}

	if (ec->input) {
		/* Drop events queued during sleep before re-enabling IRQ. */
		ideapad_ec_drain(ec, false);
		enable_irq(ec->client->irq);
	}

	return ret;
}

static DEFINE_SIMPLE_DEV_PM_OPS(ideapad_ec_pm_ops, ideapad_ec_suspend,
				ideapad_ec_resume);

static void ideapad_ec_remove(struct i2c_client *client)
{
	struct ideapad_ec *ec = i2c_get_clientdata(client);

	if (ec->input)
		disable_irq(client->irq);

	ideapad_ec_host_leave(client);
}

static void ideapad_ec_shutdown(struct i2c_client *client)
{
	struct ideapad_ec *ec = i2c_get_clientdata(client);

	if (ec && ec->input)
		disable_irq(client->irq);

	ideapad_ec_host_leave(client);
}

static int ideapad_ec_probe(struct i2c_client *client)
{
	struct ideapad_ec *ec;
	struct device *hwmon;
	int ret;

	if (!i2c_check_functionality(client->adapter,
				     I2C_FUNC_SMBUS_READ_BYTE_DATA |
				     I2C_FUNC_SMBUS_WRITE_BYTE_DATA |
				     I2C_FUNC_SMBUS_READ_WORD_DATA |
				     I2C_FUNC_SMBUS_READ_I2C_BLOCK))
		return -ENODEV;

	/* Probe presence with a read before registering any devices. */
	ret = i2c_smbus_read_word_data(client, EC_REG_FAN1);
	if (ret < 0)
		return dev_err_probe(&client->dev, ret,
				     "embedded controller does not answer\n");

	ec = devm_kzalloc(&client->dev, sizeof(*ec), GFP_KERNEL);
	if (!ec)
		return -ENOMEM;

	ec->client = client;
	ec->saved_kbd_level = -EINVAL;
	ec->saved_fan_mode = EC_FAN_MODE_PERFORMANCE;

	ret = devm_mutex_init(&client->dev, &ec->events_lock);
	if (ret)
		return ret;

	i2c_set_clientdata(client, ec);

	/* EC events should not wake the system from s2idle. */
	device_wakeup_disable(&client->dev);

	hwmon = devm_hwmon_device_register_with_info(&client->dev,
						     "ideapad_83gh_ec", client,
						     &ideapad_ec_chip_info, NULL);
	if (IS_ERR(hwmon))
		return PTR_ERR(hwmon);

	ret = ideapad_ec_kbd_probe(ec);
	if (ret)
		return ret;

	if (client->irq > 0) {
		ret = ideapad_ec_events_probe(ec);
		if (ret)
			return ret;
	}

	/* Enter host mode last so a failed probe does not leave it set. */
	ret = ideapad_ec_host_enter(client, EC_FAN_MODE_PERFORMANCE);
	if (ret)
		dev_warn(&client->dev, "entering host mode failed: %d\n", ret);

	if (ec->input)
		ideapad_ec_drain(ec, false);

	return 0;
}

static const struct of_device_id ideapad_ec_of_match[] = {
	{ .compatible = "lenovo,ideapad-5-2in1-ec" },
	{ }
};
MODULE_DEVICE_TABLE(of, ideapad_ec_of_match);

static const struct i2c_device_id ideapad_ec_id[] = {
	{ "ideapad-5-2in1-ec" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, ideapad_ec_id);

static struct i2c_driver ideapad_ec_driver = {
	.driver = {
		.name = "lenovo-ideapad-5-2in1-ec",
		.of_match_table = ideapad_ec_of_match,
		.pm = pm_sleep_ptr(&ideapad_ec_pm_ops),
	},
	.probe = ideapad_ec_probe,
	.remove = ideapad_ec_remove,
	.shutdown = ideapad_ec_shutdown,
	.id_table = ideapad_ec_id,
};
module_i2c_driver(ideapad_ec_driver);

MODULE_DESCRIPTION("Lenovo IdeaPad 5 2-in-1 (83GH) Embedded Controller driver");
MODULE_LICENSE("GPL");
