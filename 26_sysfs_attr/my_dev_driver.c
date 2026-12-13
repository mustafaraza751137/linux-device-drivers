#include <linux/module.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>

#ifdef CONFIG_OF
#include <linux/of.h>
#include <linux/mod_devicetable.h>
#else
#include <linux/gpio/machine.h>
#endif

#ifndef CONFIG_OF
static struct platform_device *my_pdev;

static struct gpiod_lookup_table pdev_gpio_table = {
    .dev_id = "my_dev_driver.0",
    .table = {
        GPIO_LOOKUP("gpio-sim.0:node0", 0, "led", GPIO_ACTIVE_HIGH),
        GPIO_LOOKUP("gpio-sim.0:node0", 1, "button", GPIO_ACTIVE_HIGH),
        { }
    },
};
#endif

struct my_dev_data {
    struct gpio_desc *led;
    struct gpio_desc *button;
};

#ifdef CONFIG_OF
static const struct of_device_id my_dev_ids[] = {
    { .compatible = "brightlight,mydev" },
    { }
};
MODULE_DEVICE_TABLE(of, my_dev_ids);
#endif

static ssize_t button_show(struct device *dev, struct device_attribute *attr, char *buf) {
    struct platform_device *pdev = to_platform_device(dev);
    struct my_dev_data *priv = platform_get_drvdata(pdev);

    int status = gpiod_get_value_cansleep(priv->button);

    return sysfs_emit(buf, "Button is %spressed (raw value: %d)\n", status ? "" : "not ", status);
}
DEVICE_ATTR_RO(button);

static ssize_t led_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count) {
    struct platform_device *pdev = to_platform_device(dev);
    struct my_dev_data *priv = platform_get_drvdata(pdev);
    int value;

    if(count < 1)
        return -EINVAL;

    value = buf[0] == '1';

    gpiod_set_value_cansleep(priv->led, value);
    return count;
}
DEVICE_ATTR_WO(led);

static int my_dev_probe(struct platform_device *pdev) {
    struct my_dev_data *priv;
    int status;
    struct device *dev = &pdev->dev;

    priv = devm_kzalloc(dev, sizeof(struct my_dev_data), GFP_KERNEL);
    if (!priv) {
        dev_err(dev, "Out of memory\n");
        return -ENOMEM;
    }

    /* 1. Request LED pin as output initialized to LOW */
    priv->led = gpiod_get(dev, "led", GPIOD_OUT_LOW);
    if (IS_ERR(priv->led)) {
        status = PTR_ERR(priv->led);
        dev_err(dev, "Failed to get 'led' GPIO: %d\n", status);
        return status;
    }

    /* 2. Request Button pin as input */
    priv->button = gpiod_get(dev, "button", GPIOD_IN);
    if (IS_ERR(priv->button)) {
        status = PTR_ERR(priv->button);
        dev_err(dev, "Failed to get 'button' GPIO: %d\n", status);
        goto free_led;
    }

    platform_set_drvdata(pdev, priv);

    status = device_create_file(dev, &dev_attr_led);
    if(status) {
        dev_err(dev, "Could not create LED attribute: %d\n", status);
        goto free_button;
    }

    status = device_create_file(dev, &dev_attr_button);
    if(status) {
        dev_err(dev, "Could not create button attribute: %d\n", status);
        goto free_led_attr;
    }

    return 0;
free_led_attr:
    device_remove_file(dev, &dev_attr_led);
free_button:
    gpiod_put(priv->button);
free_led:
    gpiod_put(priv->led);
    return status;
}

static void my_dev_remove(struct platform_device *pdev) {
    struct my_dev_data *priv = platform_get_drvdata(pdev);
    struct device *dev = &pdev->dev;

    device_remove_file(dev, &dev_attr_led);
    device_remove_file(dev, &dev_attr_button);

    gpiod_set_value_cansleep(priv->led, 0);
    gpiod_put(priv->led);
    gpiod_put(priv->button);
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

    ret = platform_driver_register(&my_dev_driver);
    if (ret) {
        pr_err("my_dev_driver: Failed to register driver: %d\n", ret);
        return ret;
    }

    pr_info("my_dev_driver: Registering lookup tables and devices for host testing\n");
    gpiod_add_lookup_table(&pdev_gpio_table);

    my_pdev = platform_device_register_simple("my_dev_driver", 0, NULL, 0);
    if (IS_ERR(my_pdev)) {
        gpiod_remove_lookup_table(&pdev_gpio_table);
        platform_driver_unregister(&my_dev_driver);
        return PTR_ERR(my_pdev);
    }

    return 0;
}

static void __exit hello_exit(void) {
    if (my_pdev)
        platform_device_unregister(my_pdev);

    gpiod_remove_lookup_table(&pdev_gpio_table);

    platform_driver_unregister(&my_dev_driver);
    pr_info("my_dev_driver: Driver unregistered\n");
}

module_init(hello_init);
module_exit(hello_exit);
#endif

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Mustafa Raza");
MODULE_DESCRIPTION("Platform driver managing per-device private data across multiple instances");
