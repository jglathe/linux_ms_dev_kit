// SPDX-License-Identifier: GPL-2.0-only
/*
 * Embedded controller driver for the Lenovo IdeaPad Slim 5x 14Q8X9 (83HL).
 *
 * Tells the controller about system suspend and resume, as Windows does for
 * Modern Standby. Without this the power LEDs stay lit and the controller keeps
 * drawing its full power during sleep.
 *
 * The protocol is from the DSDT (\_SB.PEP0._DSM, functions 3, 4, 7 and 8).
 */

#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/err.h>
#include <linux/i2c.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/pm.h>

#define EC_CMD_RESULT		0x61
#define EC_CMD_REQUEST		0x62
#define EC_REQUEST_READ		0xb0
#define EC_REQUEST_WRITE	0xb1
#define EC_RESULT_LEN		6

#define EC_REG_SCREEN		0x09
#define EC_SCREEN_OFF		BIT(2)
#define EC_REG_STANDBY		0xa6
#define EC_STANDBY_ENTER	BIT(6)
#define EC_STANDBY_EXIT		BIT(7)

/*
 * The controller needs the request and the read of its result as two separate
 * transfers. The DSDT has no delay between them, and reads were also correct
 * without one. These are safety margins, not known requirements.
 */
#define EC_RESULT_DELAY_US	2000
#define EC_READ_DELAY_US	5000
#define EC_WRITE_DELAY_US	10000

/*
 * The controller may miss messages while it is in standby. The DSDT sends the
 * standby messages up to 5 times, 50 ms apart. Try for up to a second, as a
 * missed exit would leave it in standby while the system is running.
 */
#define EC_TRIES		20
#define EC_RETRY_MS		50

static int slim5x_ec_request(struct i2c_client *client, u8 request, u8 reg, u8 val)
{
	u8 buf[] = { EC_CMD_REQUEST, request, reg, val, 0, 0 };
	int ret;

	ret = i2c_master_send(client, buf, sizeof(buf));
	if (ret < 0)
		return ret;

	return ret == sizeof(buf) ? 0 : -EIO;
}

static int slim5x_ec_read(struct i2c_client *client, u8 reg)
{
	u8 cmd = EC_CMD_RESULT;
	u8 buf[EC_RESULT_LEN];
	struct i2c_msg msgs[] = {
		{ .addr = client->addr, .len = 1, .buf = &cmd },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = sizeof(buf), .buf = buf },
	};
	int ret;

	ret = slim5x_ec_request(client, EC_REQUEST_READ, reg, 0);
	if (ret)
		return ret;

	fsleep(EC_RESULT_DELAY_US);

	ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
	if (ret < 0)
		return ret;
	if (ret != ARRAY_SIZE(msgs))
		return -EIO;

	fsleep(EC_READ_DELAY_US);

	return buf[0];
}

static int slim5x_ec_update(struct i2c_client *client, u8 reg, u8 clear, u8 set)
{
	int tries = EC_TRIES;
	int ret;

	for (;;) {
		ret = slim5x_ec_read(client, reg);
		if (ret >= 0)
			ret = slim5x_ec_request(client, EC_REQUEST_WRITE, reg,
						(ret & ~clear) | set);
		if (!ret)
			break;
		if (!--tries)
			return ret;
		msleep(EC_RETRY_MS);
	}

	fsleep(EC_WRITE_DELAY_US);

	return 0;
}

/* Failing here costs the LEDs and some power, so don't block suspend for it. */
static int slim5x_ec_suspend(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	int ret;

	ret = slim5x_ec_update(client, EC_REG_SCREEN, 0, EC_SCREEN_OFF);
	if (!ret)
		ret = slim5x_ec_update(client, EC_REG_STANDBY, 0, EC_STANDBY_ENTER);
	if (ret)
		dev_warn(dev, "failed to enter standby: %d\n", ret);

	return 0;
}

static int slim5x_ec_resume(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	int ret;

	/* These are independent, so try the second even if the first fails. */
	ret = slim5x_ec_update(client, EC_REG_STANDBY, 0, EC_STANDBY_EXIT);
	if (ret)
		dev_warn(dev, "failed to leave standby: %d\n", ret);

	ret = slim5x_ec_update(client, EC_REG_SCREEN, EC_SCREEN_OFF, 0);
	if (ret)
		dev_warn(dev, "failed to report the screen as on: %d\n", ret);

	return 0;
}

static const struct dev_pm_ops slim5x_ec_pm_ops = {
	.suspend = pm_sleep_ptr(slim5x_ec_suspend),
	.resume = pm_sleep_ptr(slim5x_ec_resume),
};

static int slim5x_ec_probe(struct i2c_client *client)
{
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	ret = slim5x_ec_read(client, EC_REG_STANDBY);
	if (ret < 0)
		return dev_err_probe(&client->dev, ret,
				     "embedded controller does not answer\n");

	return 0;
}

static const struct of_device_id slim5x_ec_of_match[] = {
	{ .compatible = "lenovo,ideapad-slim5x-ec" },
	{ }
};
MODULE_DEVICE_TABLE(of, slim5x_ec_of_match);

static const struct i2c_device_id slim5x_ec_id[] = {
	{ "ideapad-slim5x-ec" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, slim5x_ec_id);

static struct i2c_driver slim5x_ec_driver = {
	.driver = {
		.name = "lenovo-ideapad-slim5x-ec",
		.of_match_table = slim5x_ec_of_match,
		.pm = pm_sleep_ptr(&slim5x_ec_pm_ops),
	},
	.probe = slim5x_ec_probe,
	.id_table = slim5x_ec_id,
};
module_i2c_driver(slim5x_ec_driver);

MODULE_DESCRIPTION("Lenovo IdeaPad Slim 5x (83HL) Embedded Controller driver");
MODULE_LICENSE("GPL");
