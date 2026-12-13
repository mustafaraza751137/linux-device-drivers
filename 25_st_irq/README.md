# 25_st_irq — Platform Driver with MMIO & Timer Interrupts (IRQ)

A Linux platform driver combining **Memory-Mapped I/O (MMIO)** and **hardware interrupts**, demonstrating how to configure timer registers, handle timer IRQs in an ISR, and clear the hardware interrupt flag.

---

## Files

| File | Purpose |
|---|---|
| `my_timer.c` | Platform driver configuring MMIO timer registers and handling timer IRQs (`CONFIG_OF` for RPi4, x86 Local APIC read-only test for VirtualBox) |
| `rpi4_timer.dts` | Device Tree overlay defining `my_timer@fe00b400` (`0x40` bytes) and GICv2 interrupt `<0x00 0x20 0x04>` |
| `Makefile` | Builds both the kernel module (`.ko`) and device tree blob (`.dtbo`) |
| `README.md` | Usage guide for both ARM (Raspberry Pi 4) and x86 (VirtualBox) |

---

## How It Works

### 1. Mapping MMIO & Setting Up the Timer (`my_timer_probe()`)
* **Mapping registers:** `platform_get_resource(pdev, IORESOURCE_MEM, 0)` gets the physical register address and `devm_ioremap()` maps it to `hwregs`.
* **On ARM (`CONFIG_OF` enabled):**
  1. `platform_get_irq(pdev, 0)` reads the GICv2 interrupt from `rpi4_timer.dts`, and `devm_request_irq()` registers `my_timer_isr()` under the name `"RPI ARM Timer"`.
  2. Writes `0x80000` to `LOAD_REG` (`+0x00`) and `0xaa` to `CTRL_REG` (`+0x08`) to enable the timer and its interrupt.
  3. Reads `VALUE_REG` (`+0x04`) twice with `readl()` to confirm the timer is counting down.
* **On x86 VirtualBox (`CONFIG_OF` disabled):**
  `my_timer_init()` passes `DEFINE_RES_MEM(0xfee00000, 0x400)` (the x86 Local APIC MMIO region) with no IRQ resource, and `my_timer_probe()` safely performs read-only `readl()` checks on the APIC ID, Version, and Timer Count registers.

### 2. Handling & Clearing the Interrupt (`my_timer_isr()`)
* Runs in **interrupt context** each time the ARM timer counts down to `0`.
* Checks `RAWIRQL_REG` (`+0x10`); if set, writes `0x1` to `IRQCNTL_REG` (`+0x0C`) to clear the hardware interrupt flag so it does not keep re-triggering.
* Logs `"IRQ <N> occured"` with `dev_info()` and returns `IRQ_HANDLED`.

### 3. Cleanup (`my_timer_remove()`)
* On ARM, writes `0x3e0000` to `CTRL_REG` to disable the timer.
* Managed `devm_*` APIs automatically free the IRQ and unmap `hwregs`.

---

## Quick Start (x86 VirtualBox)

On x86, this verifies building, MMIO mapping, and reading live Local APIC registers (no timer IRQ fires on x86).

```bash
# 1. Build module and overlay
make

# 2. Load the driver
sudo insmod my_timer.ko
sudo dmesg | tail -n 5
# Expected:
#   my_timer_driver my_timer_driver: Resource at fee00000 (1024 Bytes in size)
#   my_timer_driver my_timer_driver: x86 APIC ID: 0x0, Version: 0x50014
#   my_timer_driver my_timer_driver: x86 APIC Timer Count: 0x...

# 3. Unload & clean up
sudo rmmod my_timer
make clean
```

---

## Quick Start (ARM / Raspberry Pi 4)

### 1. Build on Raspberry Pi (or cross-compile)
```bash
make
```

### 2. Load the Device Tree Overlay
Load the overlay dynamically (or copy `rpi4_timer.dtbo` to `/boot/firmware/overlays/` and add `dtoverlay=rpi4_timer` to `config.txt` and reboot):
```bash
sudo dtoverlay rpi4_timer.dtbo
```

### 3. Load the Driver & Verify IRQs
```bash
sudo insmod my_timer.ko
sudo dmesg | tail -n 10
# Expected:
#   my_timer_driver fe00b400.my_timer: Resource at fe00b400 (64 Bytes in size)
#   my_timer_driver fe00b400.my_timer: Timer value: 0x...
#   my_timer_driver fe00b400.my_timer: IRQ <N> occured

grep "RPI ARM Timer" /proc/interrupts
```

### 4. Unload & Clean Up
```bash
sudo rmmod my_timer
sudo dtoverlay -r rpi4_timer
make clean
```
