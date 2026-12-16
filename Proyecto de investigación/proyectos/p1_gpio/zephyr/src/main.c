#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

int main(void)
{
    if (!gpio_is_ready_dt(&led) || gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE)) {
        printk("GPIO no disponible\n");
        return 1;
    }
    for (int on = 1; ; on ^= 1) {
        if (gpio_pin_set_dt(&led, on)) {
            printk("Error GPIO\n");
            return 1;
        }
        printk("LED=%d\n", on);
        k_msleep(500);
    }
}
