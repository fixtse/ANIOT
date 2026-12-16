#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>

int main(void)
{
    const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(sht));
    if (!device_is_ready(dev)) {
        printk("SHTC3 no disponible en 0x70\n");
        return 1;
    }
    for (;;) {
        struct sensor_value t, h;
        int rc = sensor_sample_fetch(dev);
        if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_AMBIENT_TEMP, &t);
        if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_HUMIDITY, &h);
        if (rc) printk("SHTC3 error=%d\n", rc);
        else printk("T=%.2f C HR=%.2f %%\n", sensor_value_to_double(&t),
                    sensor_value_to_double(&h));
        k_sleep(K_SECONDS(2));
    }
}
