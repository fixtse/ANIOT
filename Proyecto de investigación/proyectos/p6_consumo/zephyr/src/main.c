#include <zephyr/kernel.h>
#include <zephyr/sys/poweroff.h>
#include <esp_sleep.h>

int main(void)
{
    printk("Arranque, despertar por temporizador=%d\n",
           esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER);
    k_msleep(1000);
    if (esp_sleep_enable_timer_wakeup(5000000ULL) != ESP_OK) {
        printk("Error configurando despertar\n");
        return 1;
    }
#ifdef CONFIG_PM
    for (unsigned i = 1; ; ++i) {
        k_sleep(K_SECONDS(5));
        printk("Reanudación %u, causa=%d\n", i, esp_sleep_get_wakeup_cause());
        k_busy_wait(10000);
        if (esp_sleep_enable_timer_wakeup(5000000ULL) != ESP_OK) return 1;
    }
#else
    sys_poweroff();
#endif
}
