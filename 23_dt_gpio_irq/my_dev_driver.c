#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/interrupt.h>

#ifdef CONFIG_OF
#include <linux/of.h>
#include <linux/mod_devicetable.h>
#else
/* Needed only for host testing on x86 VirtualBox */
#include <linux/gpio/consumer.h>
#include <linux/gpio/machine.h>
#endif

#ifdef CONFIG_OF
static const struct of_device_id my_dev_ids[] = {
    { .compatible = "brightlight,mydev" },
    { }
};
MODULE_DEVICE_TABLE(of, my_dev_ids);
#else
static struct platform_device *my_pdev;

static struct gpiod_lookup_table my_gpio_table = {
    .dev_id = "my_dev_driver",
    .table = {
        GPIO_LOOKUP("gpio-sim.0:node0", 1, "button", GPIO_ACTIVE_HIGH),
        { }
    },
};
#endif

static irqreturn_t my_dev_isr(int irq, void *data) {
    struct platform_device *pdev = (struct platform_device *) data;

    dev_info(&pdev->dev, "IRQ %d was triggered\n", irq);
    return IRQ_HANDLED;
}

static int my_dev_probe(struct platform_device *pdev) {
    int status, irq_nr;
    unsigned long irq_flags = 0;
    struct device *dev = &pdev->dev;

    dev_info(dev, "Probe function called\n");

#ifdef CONFIG_OF
    irq_nr = platform_get_irq(pdev, 0);
    if (irq_nr < 0) {
        dev_err(dev, "my_dev - Error reading interrupt property: %d\n", irq_nr);
        return irq_nr;
    }
#else
    struct gpio_desc *btn_gpio = devm_gpiod_get(dev, "button", GPIOD_IN);
    if (IS_ERR(btn_gpio)) {
        status = PTR_ERR(btn_gpio);
        dev_err(dev, "Failed to get gpio-sim button (%d). Did you run gpio-sim-setup.sh?\n", status);
        return status;
    }

    irq_nr = gpiod_to_irq(btn_gpio);
    if (irq_nr < 0) {
        dev_err(dev, "Failed to get IRQ from GPIO: %d\n", irq_nr);
        return irq_nr;
    }
    irq_flags = IRQF_TRIGGER_FALLING;
#endif

    dev_info(dev, "my_dev - Got IRQ number %d\n", irq_nr);

    status = devm_request_irq(dev, irq_nr, my_dev_isr, irq_flags, "my_dev_irq", pdev);
    if (status) {
        dev_err(dev, "my_dev - Error requesting interrupt: %d\n", status);
        return status;
    }

    return 0;
}

static void my_dev_remove(struct platform_device *pdev) {
    struct device *dev = &pdev->dev;
    dev_info(dev, "Remove function called\n");
}

static struct platform_driver my_dev_driver = {
    .probe = my_dev_probe,
    .remove = my_dev_remove,
    .driver = {
        .name = "my_dev_driver",
#ifdef CONFIG_OF
        .of_match_table = my_dev_ids,
#endif
    }
};

#ifdef CONFIG_OF
module_platform_driver(my_dev_driver);
#else
static int __init hello_init(void) {
    int ret;

    pr_info("%s: Init function is called\n", __func__);
    ret = platform_driver_register(&my_dev_driver);
    if (ret)
        return ret;

    gpiod_add_lookup_table(&my_gpio_table);

    my_pdev = platform_device_register_simple("my_dev_driver", -1, NULL, 0);
    if (IS_ERR(my_pdev)) {
        gpiod_remove_lookup_table(&my_gpio_table);
        platform_driver_unregister(&my_dev_driver);
        return PTR_ERR(my_pdev);
    }

    return 0;
}

static void __exit hello_exit(void) {
    pr_info("%s: Exit function is called\n", __func__);
    platform_device_unregister(my_pdev);
    gpiod_remove_lookup_table(&my_gpio_table);
    platform_driver_unregister(&my_dev_driver);
}

module_init(hello_init);
module_exit(hello_exit);
#endif

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Mustafa Raza");
MODULE_DESCRIPTION("Platform driver using GPIO interrupts");