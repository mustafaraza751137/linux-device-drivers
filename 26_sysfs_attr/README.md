# 26_sysfs_attr — Platform Driver with Sysfs Attributes

A Linux platform driver demonstrating how to expose hardware controls (`led` and `button`) directly to user space as **sysfs attribute files** under `/sys/bus/platform/devices/my_dev_driver.0/` using `DEVICE_ATTR_RO()`, `DEVICE_ATTR_WO()`, and `device_create_file()`.

---

## Files

| File | Purpose |
|---|---|
| `my_dev_driver.c` | Platform driver creating `led` (write-only) and `button` (read-only) sysfs attributes |
| `my_overlay.dts` | Device Tree overlay defining `my_device` with `led-gpio` and `button-gpio` |
| `gpio-sim-setup.sh` | Shell script to instantiate/destroy the `gpio-sim` virtual chip on x86 |
| `Makefile` | Builds both the kernel module (`.ko`) and device tree blob (`.dtbo`) |
| `README.md` | Usage guide and technical overview |

---

## How It Works

### 1. Defining Sysfs Attributes (`DEVICE_ATTR_RO` / `DEVICE_ATTR_WO`)
* **`button` (`DEVICE_ATTR_RO(button)`):** Creates a read-only (`-r--r--r--`) sysfs attribute (`dev_attr_button`) wired to `button_show()`. Writing to it from user space returns `Permission denied`.
* **`led` (`DEVICE_ATTR_WO(led)`):** Creates a write-only (`--w-------`) sysfs attribute (`dev_attr_led`) wired to `led_store()`. Reading from it returns `Permission denied`.

### 2. Sysfs Callbacks (`button_show()` & `led_store()`)
* Both callbacks receive `struct device *dev` (not `struct platform_device *`). They convert it via `to_platform_device(dev)` and retrieve the per-device `struct my_dev_data` with `platform_get_drvdata()`.
* **`button_show()`:** Reads `priv->button` via `gpiod_get_value_cansleep()` and formats the output safely for sysfs using `sysfs_emit()`.
* **`led_store()`:** Checks if the first byte written from user space (`buf[0]`) is `'1'`, updates `priv->led` via `gpiod_set_value_cansleep()`, and returns `count`.

### 3. Registering & Removing Attributes (`my_dev_probe()` & `my_dev_remove()`)
* **Order matters:** `platform_set_drvdata(pdev, priv)` is called **before** `device_create_file()` so `priv` is already available if user space accesses `/sys/.../led` or `/sys/.../button` immediately after creation.
* `device_create_file()` adds `led` and `button` under the platform device directory (`/sys/bus/platform/devices/my_dev_driver.0/`).
* `my_dev_remove()` (and error-unwind paths in `my_dev_probe()`) cleans them up with `device_remove_file()` and releases both GPIOs.

---

## Quick Start (VirtualBox x86)

### 1. Setup Virtual GPIO Chip
```bash
sudo ./gpio-sim-setup.sh
sudo gpiodetect
# Expected: gpiochip0 [gpio-sim.0:node0] (8 lines)
```

### 2. Build & Load the Driver
```bash
make
sudo insmod my_dev_driver.ko
ls -l /sys/bus/platform/devices/my_dev_driver.0/
# Expected attributes: button (-r--r--r--) and led (--w-------)
```

### 3. Test Reading the Button
```bash
# Default state
cat /sys/bus/platform/devices/my_dev_driver.0/button
# Output: Button is not pressed (raw value: 0)

# Simulate button press (line 1)
echo pull-up | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
cat /sys/bus/platform/devices/my_dev_driver.0/button
# Output: Button is pressed (raw value: 1)

# Release button
echo pull-down | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
cat /sys/bus/platform/devices/my_dev_driver.0/button
# Output: Button is not pressed (raw value: 0)
```

### 4. Test Controlling the LED
```bash
# Turn LED ON (line 0)
echo 1 | sudo tee /sys/bus/platform/devices/my_dev_driver.0/led
cat /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio0/value
# Output: 1

# Turn LED OFF
echo 0 | sudo tee /sys/bus/platform/devices/my_dev_driver.0/led
cat /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio0/value
# Output: 0
```

### 5. Verify Permissions (Expected Errors)
```bash
echo 1 > /sys/bus/platform/devices/my_dev_driver.0/button
# Expected: Permission denied (read-only attribute)

cat /sys/bus/platform/devices/my_dev_driver.0/led
# Expected: Permission denied (write-only attribute)
```

### 6. Unload & Cleanup
```bash
sudo rmmod my_dev_driver
sudo ./gpio-sim-setup.sh --cleanup
make clean
```
