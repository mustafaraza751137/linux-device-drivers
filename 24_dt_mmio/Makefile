obj-m += my_timer.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

DTC := dtc
DTC_FLAGS := -@ -I dts -O dtb

all: rpi4_timer.dtbo
	$(MAKE) -C $(KDIR) M=$(PWD) modules

rpi4_timer.dtbo: rpi4_timer.dts
	$(DTC) $(DTC_FLAGS) -o $@ $<

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f rpi4_timer.dtbo
