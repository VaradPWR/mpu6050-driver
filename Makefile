obj-m += mpu6050.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
remove:
	sudo rmmod mpu6050
	cat /proc/devices | grep mpu6050
	modinfo mpu6050
install:
	sudo insmod mpu6050.ko

