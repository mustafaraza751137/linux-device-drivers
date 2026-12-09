#include <linux/module.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/mod_devicetable.h>
#include <linux/platform_device.h>

static const struct of_device_id my_timer_ids[] = {
    { .compatible = "arm,my_timer" },
    { }
};
MODULE_DEVICE_TABLE(of, my_timer_ids);

static u32 __iomem *hwregs;

static int my_timer_probe(struct platform_device *pdev) {
    struct resource *res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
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
    writel(0xffff, hwregs);                         /* Set Load register */
    writel(readl(hwregs + 2) | (1 << 7), hwregs + 2); /* Enable the timer */
    dev_info(&pdev->dev, "Timer value: 0x%x\n", readl(hwregs + 1));
    dev_info(&pdev->dev, "Timer value: 0x%x\n", readl(hwregs + 1));
#else
    dev_info(&pdev->dev, "x86 host test: mapped MMIO (readl = 0x%x)\n", readl(hwregs));
#endif
    return 0;
}

static void my_timer_remove(struct platform_device *pdev) {
#ifdef CONFIG_OF
    writel(readl(hwregs + 2) & ~(1 << 7), hwregs + 2); /* Disable the timer */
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
    struct resource res = DEFINE_RES_MEM(0xfe00b400, 0x40);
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
MODULE_DESCRIPTION("Driver for RPI ARM timer");
