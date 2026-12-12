# MPU6050 Linux Kernel Driver (I2C / IIO)

An out-of-tree Linux kernel driver for the **InvenSense MPU6050** 6-axis IMU (3-axis accelerometer + 3-axis gyroscope + temperature sensor), developed and tested on **NVIDIA Jetson Nano (Linux 5.15 LTS, ARM64)**.

## Features & Roadmap

- [x] Out-of-tree kernel module build system (`Kbuild` / `Makefile`)
- [x] Linux I2C client driver (`struct i2c_driver`) with Device Tree (`of_match_table`) and legacy `id_table` matching
- [x] `regmap` I2C register abstraction (`devm_regmap_init_i2c`) & `devm_*` device-managed resources
- [x] `WHO_AM_I` (`0x75`) hardware verification, wake-up (`PWR_MGMT_1`), sleep-on-remove, and endian-safe (`be16_to_cpu`) burst reads
- [ ] Industrial I/O (IIO) subsystem integration (`/sys/bus/iio/devices/` channels, raw values, scales, and offsets)
- [ ] Data-Ready (`INT`) threaded IRQ handler & IIO triggered ring buffer (`kfifo`)
- [ ] Concurrency (`mutex`) & Runtime Power Management (auto-sleep when idle)
- [ ] Device Tree overlay (`.dts`) & userspace verification script

## Hardware Wiring (Jetson Nano 40-Pin Header)

| MPU6050 Pin | Jetson Nano Pin | Signal |
| :--- | :--- | :--- |
| `VCC` | Pin 1 | `3.3V` |
| `GND` | Pin 6 | `GND` |
| `SDA` | Pin 3 | `I2C1_SDA` |
| `SCL` | Pin 5 | `I2C1_SCL` |

> **Note:** Use `3.3V` (not `5V`) to keep I2C logic levels safe for the Jetson Nano.

## Build & Test

### 1. Verify hardware on I2C bus 1
```bash
sudo i2cdetect -y -r 1
# Expected: device detected at 0x68 (or 0x69 if AD0 is pulled high)
```

### 2. Build the kernel module
```bash
make
modinfo ./mpu6050.ko
```

### 3. Load the driver & instantiate the device
```bash
sudo insmod mpu6050.ko
echo mpu6050 0x68 | sudo tee /sys/bus/i2c/devices/i2c-1/new_device
dmesg | tail -n 10
```

### 4. Unload & clean up
```bash
echo 0x68 | sudo tee /sys/bus/i2c/devices/i2c-1/delete_device
sudo rmmod mpu6050
make clean
```

## License

GPL-2.0
