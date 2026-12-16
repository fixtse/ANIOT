#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>

typedef struct { float temperature, humidity; } sample_t;
K_MSGQ_DEFINE(q, sizeof(sample_t), 5, 4);

static void producer(void *a, void *b, void *c)
{
    const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(sht));
    if (!device_is_ready(dev)) {
        printk("SHTC3 no disponible\n");
        return;
    }
    for (;;) {
        struct sensor_value t, h;
        int rc = sensor_sample_fetch(dev);
        if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_AMBIENT_TEMP, &t);
        if (!rc) rc = sensor_channel_get(dev, SENSOR_CHAN_HUMIDITY, &h);
        if (rc) printk("SHTC3 error=%d\n", rc);
        else {
            sample_t s = {sensor_value_to_double(&t), sensor_value_to_double(&h)};
            k_msgq_put(&q, &s, K_FOREVER);
        }
        k_sleep(K_SECONDS(2));
    }
}
K_THREAD_DEFINE(worker, 3072, producer, NULL, NULL, NULL, 5, 0, 0);

int main(void)
{
    sample_t s;
    for (;;) {
        if (!k_msgq_get(&q, &s, K_FOREVER))
            printk("T=%.1f C HR=%.1f %%\n", (double)s.temperature, (double)s.humidity);
    }
}
