# 22_platform_misc — Platform Driver with Miscdevice Interface

A Linux platform driver combining **per-device private data (`struct my_dev_data`)** with the **`miscdevice` subsystem**, exposing each matched hardware instance as an independent `/dev/my_devX` character device.

---

## Files

| File | Purpose |
|---|---|
| `my_dev_driver.c` | Platform driver embedding `struct miscdevice` into per-instance data (`container_of`) |
| `my_overlay.dts` | Device Tree overlay defining two instances (`my_device` and `my_device2`) with separate pins |
| `gpio-sim-setup.sh` | Shell script to instantiate/destroy the `gpio-sim` virtual chip on x86 |
| `Makefile` | Builds both the kernel module (`.ko`) and device tree blob (`.dtbo`) |
| `README.md` | Usage guide and verification instructions |

---

## Architecture & How It Works

```
User Space
  │
  ├── cat /dev/my_dev0    ──► my_dev_read()  ──► reads Button (GPIO 1)
  ├── echo 1 > /dev/my_dev0 ──► my_dev_write() ──► drives LED (GPIO 0)
  │
  ├── cat /dev/my_dev1    ──► my_dev_read()  ──► reads Button (GPIO 3)
  └── echo 1 > /dev/my_dev1 ──► my_dev_write() ──► drives LED (GPIO 2)
              ▲
              │ filep->private_data = &priv->mdev
              ▼
   container_of(m, struct my_dev_data, mdev)
              │
        ┌─────┴─────────────────────────┐
        │       struct my_dev_data       │
        │  ├── led (struct gpio_desc*)  │
        │  ├── button (struct gpio_desc*)│
        │  ├── mdev (struct miscdevice) │
        │  └── name ("my_dev0" / "my_dev1")
        └───────────────────────────────┘
```

1. **`miscdevice` in Private Data**:
   Instead of a static global `struct miscdevice`, `struct miscdevice` is embedded directly into each instance's heap-allocated `struct my_dev_data`.
2. **Dynamic Device Nodes**:
   Each probed instance automatically gets its own `/dev/my_dev0`, `/dev/my_dev1` device node with dynamic minor numbers assigned by the kernel (`MISC_DYNAMIC_MINOR`, major `10`).
3. **Retrieving Instance Context (`container_of`)**:
   When user space opens `/dev/my_devX`, the misc subsystem sets `filep->private_data` to point to `&priv->mdev`. In `read` and `write`, `container_of(filep->private_data, struct my_dev_data, mdev)` resolves back to the enclosing `struct my_dev_data` to access that device's specific GPIO pins.

---

## Quick Start (Step-by-Step on VirtualBox)

### 1. Setup Virtual GPIO Chip
```bash
sudo ./gpio-sim-setup.sh
```
Verify the chip is active (8 lines on `gpio-sim.0:node0`):
```bash
sudo gpiodetect
# Expected: gpiochip0 [gpio-sim.0:node0] (8 lines)
```

### 2. Build the Driver & Overlay
```bash
make
```

### 3. Load the Driver
```bash
sudo insmod my_dev_driver.ko
```
Check kernel logs:
```bash
sudo dmesg | tail -n 10
```
Verify device nodes created under `/dev`:
```bash
ls -l /dev/my_dev*
# Expected:
# crw------- 1 root root 10, <minor0> ... /dev/my_dev0
# crw------- 1 root root 10, <minor1> ... /dev/my_dev1
```

### 4. Test Reading Button State
Read from both devices:
```bash
sudo cat /dev/my_dev0
# Output: Button is not pressed

sudo cat /dev/my_dev1
# Output: Button is not pressed
```

Simulate pressing the button on **Device 0** (pin 1 on `gpio-sim.0`):
```bash
echo pull-up | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
```
Verify Device 0 reflects the press while Device 1 remains unchanged:
```bash
sudo cat /dev/my_dev0
# Output: Button is pressed

sudo cat /dev/my_dev1
# Output: Button is not pressed
```

Release the button:
```bash
echo pull-down | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
sudo cat /dev/my_dev0
# Output: Button is not pressed
```

### 5. Test Writing to LED
Turn on Device 0's LED (pin 0):
```bash
echo 1 | sudo tee /dev/my_dev0
cat /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio0/value
# Output: 1
```

Turn off Device 0's LED:
```bash
echo 0 | sudo tee /dev/my_dev0
cat /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio0/value
# Output: 0
```

Turn on Device 1's LED (pin 2):
```bash
echo 1 | sudo tee /dev/my_dev1
cat /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio2/value
# Output: 1
```

### 6. Unload & Cleanup
```bash
sudo rmmod my_dev_driver
sudo ./gpio-sim-setup.sh --cleanup
make clean
```
Verify `/dev/my_dev*` nodes have been cleanly removed:
```bash
ls /dev/my_dev*
# Expected: ls: cannot access '/dev/my_dev*': No such file or directory
```
