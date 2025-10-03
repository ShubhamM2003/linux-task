obj-m += queue_device.o

all:
	make -C /lib/modules/$(shell uname -r)/build M=$(PWD) modules

clean:
	make -C /lib/modules/$(shell uname -r)/build M=$(PWD) clean

install:
	sudo insmod queue_device.ko
	sudo chmod 666 /dev/shubham

uninstall:
	sudo rmmod queue_device
