# Linux Device Drivers

A hands-on collection of Linux kernel loadable modules (LKMs) and character device drivers developed step-by-step on Ubuntu / x86_64 Linux.

---

## Repository Overview

| Directory | Topic | Key Concepts |
|---|---|---|
| [`01_hello`](01_hello/) | Hello World Module | `module_init`, `module_exit`, `pr_info`, Kernel Makefiles |
| [`03_gpio`](03_gpio/) | Simulated GPIO Driver | `gpio-sim`, `gpiod_lookup_table`, `gpiod_set_value_cansleep` |
| [`05_hello_cdev`](05_hello_cdev/) | Basic Character Device | `register_chrdev`, `mknod`, Major numbers, basic `.read` |
| [`07_open_cdev`](07_open_cdev/) | Device Open & Close | `.open`, `.release`, `struct inode`, `struct file`, `f_flags`, `f_mode` |
| [`08_read_write_cdev`](08_read_write_cdev/) | Reading & Writing | `.read`, `.write`, `copy_to_user`, `copy_from_user`, `loff_t *off` |
| [`09_manual_cdev`](09_manual_cdev/) | Modern `cdev` Registration | `alloc_chrdev_region`, `cdev_init`, `cdev_add`, `dev_t` |
| [`10_auto_devfile`](10_auto_devfile/) | Automatic `/dev` Creation | `class_create`, `device_create`, sysfs, uevent, udev daemon |
| [`11_kmalloc`](11_kmalloc/) | Dynamic Memory Allocation | `kmalloc`, `kfree`, `filep->private_data`, `lseek` (`default_llseek`) |
| [`12_simple_ioctl`](12_simple_ioctl/) | Basic Device Control | `ioctl`, `.unlocked_ioctl`, passing command numbers & arguments |
| [`13_ioctl`](13_ioctl/) | Custom ioctl & Struct Transfer | `_IOR`, `_IOW`, `copy_to_user`, `copy_from_user`, struct payload, `-EOPNOTSUPP` |
| [`15_dt_overlay`](15_dt_overlay/) | Device Tree Overlays | `.dts`, `.dtbo`, `dtc`, `fragment`, `__overlay__`, `compatible` matching |
| [`16_dt_dev_driver`](16_dt_dev_driver/) | Platform Drivers & Device Tree | `platform_driver`, `probe`, `remove`, `of_match_table`, `platform_device_register_simple` |
| [`17_dt_read_property`](17_dt_read_property/) | Reading Device Properties | `device_property_read_u32`, `device_property_read_string`, `PROPERTY_ENTRY_*`, `of_have_populated_dt` |
| [`18_dev_logging`](18_dev_logging/) | Structured Device Logging | `dev_info`, `dev_warn`, `dev_err`, multi-instance device identification |
| [`19_dt_dev_gpios`](19_dt_dev_gpios/) | Device Tree GPIO Descriptors | `gpiod_get`, `gpiod_set_value_cansleep`, `gpiod_lookup_table`, `gpio-sim` |
| [`20_dt_dev_data`](20_dt_dev_data/) | Driver Private Data & Multi-Instance | `devm_kzalloc`, `platform_set_drvdata`, `platform_get_drvdata`, multi-instance isolation |
| [`21_miscdev`](21_miscdev/) | Miscellaneous Character Driver | `miscdevice`, `misc_register`, `misc_deregister`, `MISC_DYNAMIC_MINOR`, Major 10 |
| [`22_platform_misc`](22_platform_misc/) | Platform Driver with Miscdevice | Embedding `miscdevice` in `priv`, `container_of`, dynamic `/dev/my_devX`, per-device read/write |
| [`23_dt_gpio_irq`](23_dt_gpio_irq/) | Platform Driver with GPIO Interrupts | `platform_get_irq`, `gpiod_to_irq`, `devm_request_irq`, `IRQF_TRIGGER_FALLING`, `gpio-sim` |
| [`24_dt_mmio`](24_dt_mmio/) | Platform Driver with MMIO | `platform_get_resource`, `IORESOURCE_MEM`, `devm_ioremap`, `readl`, `writel` |
| [`25_st_irq`](25_st_irq/) | Platform Driver with MMIO & Timer IRQ | `platform_get_irq`, `devm_request_irq`, `devm_ioremap`, clearing timer IRQ registers |
| [`26_sysfs_attr`](26_sysfs_attr/) | Platform Driver with Sysfs Attributes | `DEVICE_ATTR_RO`, `DEVICE_ATTR_WO`, `device_create_file`, `sysfs_emit`, `to_platform_device` |

---

## Prerequisites & Building

### Kernel Headers & Build Tools
Ensure build tools and the kernel headers matching your running kernel are installed:
```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r)
```

### Building a Module
Navigate to any driver folder and run `make`:
```bash
cd 10_auto_devfile
make
sudo insmod auto_devfile.ko
sudo dmesg | tail -n 10
sudo rmmod auto_devfile
make clean
```

