// SPDX-License-Identifier: GPL-2.0
#include <linux/bits.h>
#include <linux/i2c.h>
#include <linux/iio/iio.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regmap.h>

#define MPU6050_REG_ACCEL_XOUT_H	0x3B
#define MPU6050_REG_ACCEL_YOUT_H	0x3D
#define MPU6050_REG_ACCEL_ZOUT_H	0x3F
#define MPU6050_REG_TEMP_OUT_H		0x41
#define MPU6050_REG_GYRO_XOUT_H		0x43
#define MPU6050_REG_GYRO_YOUT_H		0x45
#define MPU6050_REG_GYRO_ZOUT_H		0x47
#define MPU6050_REG_PWR_MGMT_1		0x6B
#define MPU6050_REG_WHO_AM_I		0x75

#define MPU6050_PWR_MGMT_1_SLEEP	BIT(6)
#define MPU6050_WHO_AM_I_VAL		0x68

/* Default full-scale sensitivities:
 * Accel +/-2g: 9.80665 / 16384 = 0.000598 m/s^2 per LSB
 * Gyro +/-250 dps: (250 * pi / 180) / 32768 = 0.000133 rad/s per LSB
 */
#define MPU6050_ACCEL_SCALE_MICRO	598
#define MPU6050_GYRO_SCALE_MICRO	133

struct mpu6050_data {
	struct device *dev;
	struct regmap *regmap;
};

static const struct regmap_config mpu6050_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = MPU6050_REG_WHO_AM_I,
};

#define MPU6050_CHAN(_type, _axis, _reg) {			\
	.type = _type,						\
	.modified = 1,						\
	.channel2 = IIO_MOD_##_axis,				\
	.address = _reg,					\
	.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),		\
	.info_mask_shared_by_type = BIT(IIO_CHAN_INFO_SCALE),	\
}

static const struct iio_chan_spec mpu6050_channels[] = {
	MPU6050_CHAN(IIO_ACCEL, X, MPU6050_REG_ACCEL_XOUT_H),
	MPU6050_CHAN(IIO_ACCEL, Y, MPU6050_REG_ACCEL_YOUT_H),
	MPU6050_CHAN(IIO_ACCEL, Z, MPU6050_REG_ACCEL_ZOUT_H),
	MPU6050_CHAN(IIO_ANGL_VEL, X, MPU6050_REG_GYRO_XOUT_H),
	MPU6050_CHAN(IIO_ANGL_VEL, Y, MPU6050_REG_GYRO_YOUT_H),
	MPU6050_CHAN(IIO_ANGL_VEL, Z, MPU6050_REG_GYRO_ZOUT_H),
	{
		.type = IIO_TEMP,
		.address = MPU6050_REG_TEMP_OUT_H,
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW) |
				      BIT(IIO_CHAN_INFO_OFFSET) |
				      BIT(IIO_CHAN_INFO_SCALE),
	},
};

static int mpu6050_read_raw(struct iio_dev *indio_dev,
			    struct iio_chan_spec const *chan,
			    int *val, int *val2, long mask)
{
	struct mpu6050_data *data = iio_priv(indio_dev);
	__be16 raw_val;
	int ret;

	switch (mask) {
	case IIO_CHAN_INFO_RAW:
		ret = regmap_bulk_read(data->regmap, chan->address,
				       &raw_val, sizeof(raw_val));
		if (ret)
			return ret;
		*val = (s16)be16_to_cpu(raw_val);
		return IIO_VAL_INT;

	case IIO_CHAN_INFO_SCALE:
		switch (chan->type) {
		case IIO_ACCEL:
			*val = 0;
			*val2 = MPU6050_ACCEL_SCALE_MICRO;
			return IIO_VAL_INT_PLUS_MICRO;
		case IIO_ANGL_VEL:
			*val = 0;
			*val2 = MPU6050_GYRO_SCALE_MICRO;
			return IIO_VAL_INT_PLUS_MICRO;
		case IIO_TEMP:
			/* 1000 / 340 = 2.941176 milli-degC per LSB */
			*val = 2;
			*val2 = 941176;
			return IIO_VAL_INT_PLUS_MICRO;
		default:
			return -EINVAL;
		}

	case IIO_CHAN_INFO_OFFSET:
		if (chan->type == IIO_TEMP) {
			/* 36.53 * 340 = 12420 */
			*val = 12420;
			return IIO_VAL_INT;
		}
		return -EINVAL;

	default:
		return -EINVAL;
	}
}

static const struct iio_info mpu6050_iio_info = {
	.read_raw = mpu6050_read_raw,
};

static int mpu6050_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct iio_dev *indio_dev;
	struct mpu6050_data *data;
	unsigned int whoami;
	int ret;

	indio_dev = devm_iio_device_alloc(dev, sizeof(*data));
	if (!indio_dev)
		return -ENOMEM;

	data = iio_priv(indio_dev);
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

	indio_dev->name = "mpu6050";
	indio_dev->modes = INDIO_DIRECT_MODE;
	indio_dev->channels = mpu6050_channels;
	indio_dev->num_channels = ARRAY_SIZE(mpu6050_channels);
	indio_dev->info = &mpu6050_iio_info;

	ret = devm_iio_device_register(dev, indio_dev);
	if (ret) {
		dev_err(dev, "failed to register IIO device: %d\n", ret);
		return ret;
	}

	dev_info(dev, "MPU6050 IIO device registered\n");
	return 0;
}

static int mpu6050_remove(struct i2c_client *client)
{
	struct mpu6050_data *data = i2c_get_clientdata(client);

	regmap_write(data->regmap, MPU6050_REG_PWR_MGMT_1,
		     MPU6050_PWR_MGMT_1_SLEEP);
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
