#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/kfd_sysfs.h>
#include <linux/delay.h>
#include <stdint.h>
#include <stdio.h>

#define MPU_NAME "mpu6050"
#define MPU6050_ADDR 0x68
#define MPU6050_PWR_MGMT 0x6B
#define MPU6050_ACCEL_XOUT_H 0x3B
#define WHO_AM_I 0x75

static int mpu6050_read(struct i2c_client *client, int16_t *ax, int16_t *ay, int16_t *az, int16_t *temp, int16_t *gx, int16_t *gy, int16_t *gz)
{
    uint8_t buf[14];
    int ret;

    ret = i2c_smbus_read_i2c_block_data(client, MPU6050_ACCEL_XOUT_H, 14, buf);
    if (ret < 0) {
        dev_err(&client->dev, "Failed to read data from MPU6050\n");
        return ret;
    }

    *ax = (buf[0] << 8) | buf[1];
    *ay = (buf[2] << 8) | buf[3];
    *az = (buf[4] << 8) | buf[5];
    *temp = (buf[6] << 8) | buf[7];
    *gx = (buf[8] << 8) | buf[9];
    *gy = (buf[10] << 8) | buf[11];
    *gz = (buf[12] << 8) | buf[13];

    return 0;
}    // read function

static ssize_t all_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    struct i2c_client *client = to_i2c_client(dev);
    int16_t ax, ay, az, temp, gx, gy, gz;
    int ret;

    ret = mpu6050_read(client, &ax, &ay, &az, &temp, &gx, &gy, &gz);
    if (ret < 0) {
        return ret;
    }

    return sprintf(buf, "Accel: %d %d %d Temp: %d Gyro: %d %d %d\n", ax, ay, az, temp, gx, gy, gz);
}

static DEVICE_ATTR_RO(all);

static struct attribute *mpu6050_attrs[] = {
    &dev_attr_all.attr,
    NULL,
};

static const struct attribute_group mpu6050_attr_group = {
    .attrs = mpu6050_attrs,
};

static int mpu6050_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
    int ret;
    uint8_t who_am_i;

    // Wake up the MPU6050
    ret = i2c_smbus_write_byte_data(client, MPU6050_PWR_MGMT, 0x00);
    if (ret < 0) {
        dev_err(&client->dev, "Failed to wake up MPU6050\n");
        return ret;
    }

    // Verify the device ID
    who_am_i = i2c_smbus_read_byte_data(client, WHO_AM_I);
    if (who_am_i != 0x68 && who_am_i != 0x74) {
        dev_err(&client->dev, "MPU6050 not found (WHO_AM_I = 0x%02x)\n", who_am_i);
        return -ENODEV;
    }

    ret = sysfs_create_group(&client->dev.kobj, &mpu6050_attr_group);
    if (ret) {
        dev_err(&client->dev, "Failed to create sysfs group\n");
        return ret;
    }

    dev_info(&client->dev, "MPU6050 initialized successfully\n");
    return 0;
}

static int mpu6050_remove(struct i2c_client *client)
{
    sysfs_remove_group(&client->dev.kobj, &mpu6050_attr_group);
    return 0;
}

static const struct i2c_device_id mpu6050_id[] = {
    { MPU_NAME, 0 },
    { }
};
MODULE_DEVICE_TABLE(i2c, mpu6050_id);

#ifdef CONFIG_OF
static const struct of_device_id mpu6050_of_match[] = {
    { .compatible = "invensense,mpu6050" },
    { }
};
MODULE_DEVICE_TABLE(of, mpu6050_of_match);
#endif

static struct i2c_driver mpu6050_driver = {
    .driver = {
        .name = MPU_NAME,
        .of_match_table = of_match_ptr(mpu6050_of_match),
    },
    .probe = mpu6050_probe,
    .remove = mpu6050_remove,
    .id_table = mpu6050_id,
};

module_i2c_driver(mpu6050_driver);
MODULE_AUTHOR("VARAD");
MODULE_DESCRIPTION("MPU6050 I2C Driver");
MODULE_LICENSE("GPL");      

