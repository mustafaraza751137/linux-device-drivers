# 23_dt_gpio_irq — Platform Driver with GPIO Interrupts (IRQ)

A Linux platform driver demonstrating how to register and handle **GPIO hardware interrupts** using `platform_get_irq()` (Device Tree on ARM) and `devm_gpiod_get()` + `gpiod_to_irq()` (`gpio-sim` on x86 VirtualBox), with `devm_request_irq()`.

---

## Files

| File | Purpose |
|---|---|
| `my_dev_driver.c` | Platform driver registering a falling-edge IRQ handler (`my_dev_isr`) |
| `my_overlay.dts` | Device Tree overlay defining `my_device` with `interrupts-extended = <&gpio 20 2>` |
| `gpio-sim-setup.sh` | Shell script to instantiate/destroy the `gpio-sim` virtual chip on x86 |
| `Makefile` | Builds both the kernel module (`.ko`) and device tree blob (`.dtbo`) |
| `README.md` | Usage guide and verification instructions |

---

## How It Works

### 1. Finding the IRQ Number & Trigger Type (`my_dev_probe()`)
* **On ARM (`CONFIG_OF` enabled):**
  `my_overlay.dts` has `interrupts-extended = <&gpio 20 2>;` (`&gpio` = GPIO controller, `20` = pin 20, `2` = falling edge).
  `platform_get_irq(pdev, 0)` reads this from the Device Tree and gives us the Linux IRQ number. Since the Device Tree already tells the kernel to use a falling edge (`2`), we leave `irq_flags = 0`.
* **On x86 VirtualBox (`CONFIG_OF` disabled):**
  Since x86 has no Device Tree, `hello_init()` sets up a lookup table (`my_gpio_table`) pointing to `gpio-sim.0:node0` line `1` (`button`) and registers a dummy `platform_device`.
  Inside `my_dev_probe()`, `devm_gpiod_get()` grabs that simulated pin, `gpiod_to_irq()` gets its Linux IRQ number, and `irq_flags` is set to `IRQF_TRIGGER_FALLING` so the interrupt fires when the pin drops from `1` to `0` (`pull-up` → `pull-down`).

### 2. Registering the Interrupt Handler (`devm_request_irq()`)
`my_dev_probe()` connects our handler function using `devm_request_irq(dev, irq_nr, my_dev_isr, irq_flags, "my_dev_irq", pdev)`:
* `dev` — links the IRQ to this device so the kernel automatically frees the IRQ (and GPIO) when you run `rmmod` or if `my_dev_probe()` fails.
* `irq_nr` — the IRQ number from step 1.
* `my_dev_isr` — the function to run whenever the interrupt happens.
* `irq_flags` — when to trigger (`0` if Device Tree already set it, or `IRQF_TRIGGER_FALLING` on x86).
* `"my_dev_irq"` — the name shown in `/proc/interrupts`.
* `pdev` — passed back to `my_dev_isr()` as `data` so the handler knows which device triggered it.

### 3. Running the Interrupt Handler (`my_dev_isr()`)
* Runs immediately when the falling edge happens (in **interrupt context**, so it must be quick and cannot sleep or use functions like `msleep()`).
* Converts `data` back to `struct platform_device *` so it can log with `dev_info()`.
* Prints `IRQ <N> was triggered` to `dmesg` and returns `IRQ_HANDLED` to let the kernel know the interrupt was handled.

---

## Quick Start (Step-by-Step on VirtualBox)

### 1. Setup Virtual GPIO Chip
```bash
sudo ./gpio-sim-setup.sh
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
sudo dmesg | tail -n 10
```
**Expected output:**
```text
hello_init: Init function is called
my_dev_driver my_dev_driver: Probe function called
my_dev_driver my_dev_driver: my_dev - Got IRQ number 24
```

Verify the interrupt is registered in `/proc/interrupts`:
```bash
grep my_dev_irq /proc/interrupts
# Expected: 24:  0  0  0  0  irq_sim  1  my_dev_irq
```

### 4. Trigger the Falling-Edge Interrupt
Toggle line 1 (`sim_gpio1`) from HIGH (`pull-up`) to LOW (`pull-down`) to generate a falling edge (`1 → 0`):
```bash
echo pull-up   | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
echo pull-down | sudo tee /sys/devices/platform/gpio-sim.0/gpiochip0/sim_gpio1/pull
```
Check `dmesg`:
```bash
sudo dmesg | tail -n 5
# Expected:
#   my_dev_driver my_dev_driver: IRQ 24 was triggered
```

### 5. Unload & Cleanup
```bash
sudo rmmod my_dev_driver
sudo ./gpio-sim-setup.sh --cleanup
make clean
```
