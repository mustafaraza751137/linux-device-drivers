# 24_dt_mmio — Platform Driver with Memory-Mapped I/O (MMIO)

A Linux platform driver demonstrating how to read hardware memory resources from Device Tree, map physical peripheral registers into kernel virtual memory with `devm_ioremap()`, and safely access them using `readl()` / `writel()`.

---

## Files

| File | Purpose |
|---|---|
| `my_timer.c` | Platform driver mapping MMIO timer registers (RPi4 ARM Timer on `CONFIG_OF`, x86 Local APIC on VirtualBox) |
| `rpi4_timer.dts` | Device Tree overlay defining `my_timer@fe00b400` (`0x40` bytes) |
| `Makefile` | Builds both the kernel module (`.ko`) and device tree blob (`.dtbo`) |
| `README.md` | Usage guide and technical overview |

---

## How It Works

### 1. Getting & Mapping the MMIO Region (`my_timer_probe()`)
* **Fetching the address:** `platform_get_resource(pdev, IORESOURCE_MEM, 0)` reads the physical base address and size (`resource_size(res)`) attached to the platform device.
  * **On ARM (`CONFIG_OF`):** Comes from `reg = <0x00 0xfe00b400 0x40>;` in `rpi4_timer.dts` (Raspberry Pi 4 ARM Timer).
  * **On x86 VirtualBox (`!CONFIG_OF`):** `my_timer_init()` passes `DEFINE_RES_MEM(0xfee00000, 0x400)` (the x86 Local APIC MMIO region) via `platform_device_register_simple()`.
* **Mapping into kernel virtual memory:** `devm_ioremap()` maps the physical address into a kernel virtual `__iomem` pointer (`hwregs`). Because it uses `devm_`, the kernel automatically unmaps it on `rmmod` or probe failure.

### 2. Reading & Writing Hardware Registers (`readl()` / `writel()`)
* Direct pointer dereferencing (`*hwregs`) is unsafe for MMIO because the compiler can cache or reorder accesses. `readl()` and `writel()` enforce real hardware reads/writes and memory ordering.
* Because `hwregs` is a `u32 __iomem *` (4 bytes per step), `hwregs + 1` accesses offset `+0x04` and `hwregs + 2` accesses offset `+0x08`:
  * **ARM (`CONFIG_OF`):** `my_timer_probe()` writes `0xffff` to the Load register (`hwregs`), sets bit 7 of the Control register (`hwregs + 2`) to start the timer, and reads the Value register (`hwregs + 1`) twice. `my_timer_remove()` clears bit 7 (`& ~(1 << 7)`) to stop the timer.
  * **x86 (`!CONFIG_OF`):** `my_timer_probe()` safely performs read-only `readl()` calls on the Local APIC ID (`+0x20`), Version (`+0x30`), and Timer Current Count (`+0x390`) registers.

---

## Quick Start (VirtualBox)

### 1. Build the Driver & Overlay
```bash
make
```

### 2. Load & Verify
```bash
sudo insmod my_timer.ko
sudo dmesg | tail -n 6
```
**Expected output:**
```text
my_timer_driver my_timer_driver: Resource at fee00000 (1024 Bytes in size)
my_timer_driver my_timer_driver: x86 APIC ID: 0x0, Version: 0x50014
my_timer_driver my_timer_driver: x86 APIC Timer Count: 0x...
my_timer_driver my_timer_driver: x86 APIC Timer Count: 0x...
```

### 3. Unload & Cleanup
```bash
sudo rmmod my_timer
make clean
```
