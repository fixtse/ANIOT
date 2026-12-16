#include <zephyr/kernel.h>
#include <zephyr/drivers/adc.h>

static const struct adc_dt_spec adc = ADC_DT_SPEC_GET(DT_PATH(zephyr_user));
K_SEM_DEFINE(pending, 0, 1);
static void notify(struct k_timer *timer) { k_sem_give(&pending); }
K_TIMER_DEFINE(period, notify, NULL);

static int measure(int32_t *mv)
{
    uint16_t raw;
    struct adc_sequence seq = {.buffer = &raw, .buffer_size = sizeof(raw)};
    int rc = adc_sequence_init_dt(&adc, &seq);
    if (rc) return rc;
    int32_t sum = 0;
    for (int i = 0; i < 16; ++i) {
        rc = adc_read_dt(&adc, &seq);
        if (rc) return rc;
        sum += raw;
    }
    *mv = (sum + 8) / 16;
    return adc_raw_to_millivolts_dt(&adc, mv);
}

int main(void)
{
    if (!adc_is_ready_dt(&adc) || adc_channel_setup_dt(&adc)) {
        printk("ADC no disponible\n");
        return 1;
    }
    k_timer_start(&period, K_SECONDS(1), K_SECONDS(1));
    for (;;) {
        k_sem_take(&pending, K_FOREVER);
        int32_t mv;
        int rc = measure(&mv);
        if (rc) printk("ADC error=%d\n", rc);
        else if (mv < 200 || mv > 1325) printk("%d mV fuera de rango\n", (int)mv);
        else {
            double f = (mv - 200) / 1125.0;
            printk("%d mV distancia=%.2f cm\n", (int)mv, 1 / ((1 - f) / 30 + f / 4));
        }
    }
}
