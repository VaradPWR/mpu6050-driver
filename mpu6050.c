// SPDX-License-Identifier: GPL-2.0
#include <linux/bits.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regmap.h>

#define MPU6050_REG_ACCEL_XOUT_H	0x3B
#define MPU6050_REG_PWR_MGMT_1		0x6B
#define MPU6050_REG_WHO_AM_I		0x75

#define MPU6050_PWR_MGMT_1_SLEEP	BIT(6)
#define MPU6050_WHO_AM_I_VAL		0x68

struct mpu6050_data {
	struct device *dev;
	struct regmap *regmap;
};

static const struct regmap_config mpu6050_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = MPU6050_REG_WHO_AM_I,
};

static int mpu6050_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct mpu6050_data *data;
	unsigned int whoami;
	__be16 accel_raw[3];
	int ret;

	data = devm_kzalloc(dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	data->dev = dev;
	data->regmap = devm_regmap_init_i2c(client, &mpu6050_regmap_config);
	if (IS_ERR(data->regmap))
		return PTR_ERR(data->regmap);

	i2c_set_clientdata(client, data);

	ret = regmap_read(data->regmap, MPU6050_REG_WHO_AM_I, &whoami);
	if (ret) {
		dev_err(dev, "failed to read WHO_AM_I: %d\n", ret);
		return ret;
	}

	if (whoami != MPU6050_WHO_AM_I_VAL) {
		dev_err(dev, "unexpected WHO_AM_I: 0x%02x\n", whoami);
		return -ENODEV;
	}

	/* Wake up the sensor (clear SLEEP bit) */
	ret = regmap_write(data->regmap, MPU6050_REG_PWR_MGMT_1, 0x00);
	if (ret) {
		dev_err(dev, "failed to wake MPU6050: %d\n", ret);
		return ret;
	}

	/* Burst-read 6 bytes (X, Y, Z accel) */
	ret = regmap_bulk_read(data->regmap, MPU6050_REG_ACCEL_XOUT_H,
			       accel_raw, sizeof(accel_raw));
	if (ret) {
		dev_err(dev, "failed to read accel data: %d\n", ret);
		return ret;
	}

	dev_info(dev, "MPU6050 ready! Raw accel X=%d Y=%d Z=%d\n",
		 (s16)be16_to_cpu(accel_raw[0]),
		 (s16)be16_to_cpu(accel_raw[1]),
		 (s16)be16_to_cpu(accel_raw[2]));

	return 0;
}

static int mpu6050_remove(struct i2c_client *client)
{
	struct mpu6050_data *data = i2c_get_clientdata(client);

	/* Put sensor back to sleep on remove */
	regmap_write(data->regmap, MPU6050_REG_PWR_MGMT_1,
		     MPU6050_PWR_MGMT_1_SLEEP);
	dev_info(data->dev, "MPU6050 put to sleep and removed\n");
	return 0;
}

static const struct of_device_id mpu6050_of_match[] = {
	{ .compatible = "invensense,mpu6050" },
	{ }
};
MODULE_DEVICE_TABLE(of, mpu6050_of_match);

static const struct i2c_device_id mpu6050_id[] = {
	{ "mpu6050", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, mpu6050_id);

static struct i2c_driver mpu6050_driver = {
	.driver = {
		.name = "mpu6050",
		.of_match_table = mpu6050_of_match,
	},
	.probe_new = mpu6050_probe,
	.remove = mpu6050_remove,
	.id_table = mpu6050_id,
};
module_i2c_driver(mpu6050_driver);

MODULE_AUTHOR("VRD");
MODULE_DESCRIPTION("MPU6050 IMU IIO Driver");
MODULE_LICENSE("GPL");
