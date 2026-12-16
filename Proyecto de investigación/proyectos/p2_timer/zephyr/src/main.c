#include <zephyr/kernel.h>

// El kernel cuenta los vencimientos. El hilo imprime fuera de la interrupción.
K_TIMER_DEFINE(reloj, NULL, NULL);

int main(void)
{
    int64_t last = k_uptime_get();
    k_timer_start(&reloj, K_SECONDS(1), K_SECONDS(1));
    for (;;) {
        unsigned n = k_timer_status_sync(&reloj);
        int64_t now = k_uptime_get();
        printk("avisos=%u intervalo_ms=%lld\n", n, (long long)(now - last));
        last = now;
    }
}
