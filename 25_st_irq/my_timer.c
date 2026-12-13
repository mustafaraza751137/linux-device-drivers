#include <linux/module.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/mod_devicetable.h>
#include <linux/platform_device.h>

static const struct of_device_id my_timer_ids[] = {
    { .compatible = "arm,my_timer" },
    { }
};
MODULE_DEVICE_TABLE(of, my_timer_ids);

static u32 __iomem *hwregs;

#define LOAD_REG    (0x00 / 4)
#define VALUE_REG   (0x04 / 4)
#define CTRL_REG    (0x08 / 4)
#define IRQCNTL_REG (0x0C / 4)
#define RAWIRQL_REG (0x10 / 4)

#ifdef CONFIG_OF
static irqreturn_t my_timer_isr(int irq, void *data) {
    struct device *dev = (struct device *) data;

    if (readl(hwregs + RAWIRQL_REG))
        writel(0x1, hwregs + IRQCNTL_REG);

    dev_info(dev, "IRQ %d occured\n", irq);
    return IRQ_HANDLED;
}
#endif

static int my_timer_probe(struct platform_device *pdev) {
    struct resource *res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
#ifdef CONFIG_OF
    int irq, status;
#endif

    if (!res) {
        dev_err(&pdev->dev, "Error could not get resource\n");
        return -ENODEV;
    }

    dev_info(&pdev->dev, "Resource at %llx (%llu Bytes in size)\n",
             (unsigned long long)res->start, (unsigned long long)resource_size(res));

    hwregs = devm_ioremap(&pdev->dev, res->start, resource_size(res));
    if (!hwregs) {
        dev_err(&pdev->dev, "Error could not map resource\n");
        return -ENODEV;
    }

#ifdef CONFIG_OF
    irq = platform_get_irq(pdev, 0);
    if (irq < 0) {
        dev_err(&pdev->dev, "Error could not get IRQ\n");
        return irq;
    }

    status = devm_request_irq(&pdev->dev, irq, my_timer_isr, 0, "RPI ARM Timer", &pdev->dev);
    if (status) {
        dev_err(&pdev->dev, "Error requesting IRQ %d\n", irq);
        return status;
    }

    /* Set Load register */
    writel(0x80000, hwregs + LOAD_REG);

    /* Enable the timer with IRQ */
    writel(0xaa, hwregs + CTRL_REG);

    dev_info(&pdev->dev, "Timer value: 0x%x\n", readl(hwregs + VALUE_REG));
    dev_info(&pdev->dev, "Timer value: 0x%x\n", readl(hwregs + VALUE_REG));
#else
    dev_info(&pdev->dev, "x86 APIC ID: 0x%x, Version: 0x%x\n",
             readl(hwregs + 0x20 / 4), readl(hwregs + 0x30 / 4));
    dev_info(&pdev->dev, "x86 APIC Timer Count: 0x%x\n", readl(hwregs + 0x390 / 4));
#endif
    return 0;
}

static void my_timer_remove(struct platform_device *pdev) {
#ifdef CONFIG_OF
    writel(0x3e0000, hwregs + CTRL_REG); /* Disable the timer */
#endif
}

static struct platform_driver my_timer_driver = {
    .probe = my_timer_probe,
    .remove = my_timer_remove,
    .driver = {
        .name = "my_timer_driver",
        .of_match_table = my_timer_ids,
    }
};

#ifdef CONFIG_OF
module_platform_driver(my_timer_driver);
#else
static struct platform_device *my_pdev;

static int __init my_timer_init(void) {
    struct resource res = DEFINE_RES_MEM(0xfee00000, 0x400);
    int ret = platform_driver_register(&my_timer_driver);
    if (ret)
        return ret;

    my_pdev = platform_device_register_simple("my_timer_driver", -1, &res, 1);
    if (IS_ERR(my_pdev)) {
        platform_driver_unregister(&my_timer_driver);
        return PTR_ERR(my_pdev);
    }
    return 0;
}

static void __exit my_timer_exit(void) {
    platform_device_unregister(my_pdev);
    platform_driver_unregister(&my_timer_driver);
}

module_init(my_timer_init);
module_exit(my_timer_exit);
#endif

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Mustafa Raza");
MODULE_DESCRIPTION("Driver for RPI ARM timer with IRQ");
