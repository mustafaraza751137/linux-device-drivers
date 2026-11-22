#include <linux/module.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/miscdevice.h>

#ifdef CONFIG_OF
#include <linux/of.h>
#include <linux/mod_devicetable.h>
#else
/* Needed only for host testing on x86 VirtualBox */
#include <linux/gpio/machine.h>
#endif

#ifdef CONFIG_OF
static const struct of_device_id my_dev_ids[] = {
    { .compatible = "brightlight,mydev" },
    { }
};
MODULE_DEVICE_TABLE(of, my_dev_ids);

#else

static struct platform_device *my_pdev1, *my_pdev2;

static struct gpiod_lookup_table pdev1_gpio_table = {
    .dev_id = "my_dev_driver.0",
    .table = {
        GPIO_LOOKUP("gpio-sim.0:node0", 0, "led", GPIO_ACTIVE_HIGH),
        GPIO_LOOKUP("gpio-sim.0:node0", 1, "button", GPIO_ACTIVE_HIGH),
        { }
    },
};

static struct gpiod_lookup_table pdev2_gpio_table = {
    .dev_id = "my_dev_driver.1",
    .table = {
        GPIO_LOOKUP("gpio-sim.0:node0", 2, "led", GPIO_ACTIVE_HIGH),
        GPIO_LOOKUP("gpio-sim.0:node0", 3, "button", GPIO_ACTIVE_HIGH),
        { }
    },
};
#endif

struct my_dev_data {
    struct gpio_desc *led;
    struct gpio_desc *button;
    struct miscdevice mdev;
    char name[16];
};

static int devcnt = 0;

static inline struct my_dev_data *to_my_dev_data(struct file *filep)
{
    struct miscdevice *m = filep->private_data;
    return container_of(m, struct my_dev_data, mdev);
}

static ssize_t my_dev_read(struct file *filep, char __user *user_buf, size_t len, loff_t *off) {
    struct my_dev_data *priv = to_my_dev_data(filep);
    char text[64];
    int status, text_len;
    int not_copied, delta, to_copy;

    status = gpiod_get_value_cansleep(priv->button);
    text_len = snprintf(text, sizeof(text), "Button is %spressed\n", status ? "" : "not ");
    if (text_len < 0)
        return -EFAULT;

    if (*off >= text_len)
        return 0;

    to_copy = (len + *off) < text_len ? len : (text_len - *off);

    not_copied = copy_to_user(user_buf, &text[*off], to_copy);
    delta = to_copy - not_copied;

    *off += delta;
    return delta;
}

static ssize_t my_dev_write(struct file *filep, const char __user *user_buf, size_t len, loff_t *off) {
    struct my_dev_data *priv = to_my_dev_data(filep);
    char val;

    if (len == 0)
        return 0;

    if (copy_from_user(&val, user_buf, 1))
        return -EFAULT;

    if (val == '0')
        gpiod_set_value_cansleep(priv->led, 0);
    else if (val == '1')
        gpiod_set_value_cansleep(priv->led, 1);

    return len;
} 

static struct file_operations fops = {
    .read = my_dev_read,
    .write = my_dev_write,
};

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

    /* 3. Read Button state */
    status = gpiod_get_value_cansleep(priv->button);
    dev_info(dev, "Button is %spressed (raw value: %d)\n", status ? "" : "not ", status);

    priv->mdev.fops = &fops;
    priv->mdev.minor = MISC_DYNAMIC_MINOR;
    snprintf(priv->name, sizeof(priv->name), "my_dev%d", devcnt++);
    priv->mdev.name = priv->name;

    status = misc_register(&priv->mdev);
    if (status) {
        dev_err(dev, "Could not register miscdevice\n");
        goto free_button;
    }

    platform_set_drvdata(pdev, priv);
    return 0;

free_button:
    gpiod_put(priv->button);
free_led:
    gpiod_put(priv->led);
    return status;
}

static void my_dev_remove(struct platform_device *pdev) {
    struct my_dev_data *priv = platform_get_drvdata(pdev);

    devcnt--;
    misc_deregister(&priv->mdev);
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
    gpiod_add_lookup_table(&pdev1_gpio_table);
    gpiod_add_lookup_table(&pdev2_gpio_table);

    my_pdev1 = platform_device_register_simple("my_dev_driver", 0, NULL, 0);
    if (IS_ERR(my_pdev1)) {
        gpiod_remove_lookup_table(&pdev1_gpio_table);
        gpiod_remove_lookup_table(&pdev2_gpio_table);
        platform_driver_unregister(&my_dev_driver);
        return PTR_ERR(my_pdev1);
    }

    my_pdev2 = platform_device_register_simple("my_dev_driver", 1, NULL, 0);
    if (IS_ERR(my_pdev2)) {
        platform_device_unregister(my_pdev1);
        gpiod_remove_lookup_table(&pdev2_gpio_table);
        gpiod_remove_lookup_table(&pdev1_gpio_table);
        platform_driver_unregister(&my_dev_driver);
        return PTR_ERR(my_pdev2);
    }

    return 0;
}

static void __exit hello_exit(void) {
    if (my_pdev2)
        platform_device_unregister(my_pdev2);
    if (my_pdev1)
        platform_device_unregister(my_pdev1);

    gpiod_remove_lookup_table(&pdev2_gpio_table);
    gpiod_remove_lookup_table(&pdev1_gpio_table);

    platform_driver_unregister(&my_dev_driver);
    pr_info("my_dev_driver: Driver unregistered\n");
}

module_init(hello_init);
module_exit(hello_exit);
#endif

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Mustafa Raza");
MODULE_DESCRIPTION("Platform driver managing per-device private data across multiple instances");
