#include <stdio.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void tick(void *arg)
{
    xTaskNotifyGive((TaskHandle_t)arg); // ESP_TIMER_TASK, fuera de interrupción
}

void app_main(void)
{
    esp_timer_handle_t timer;
    const esp_timer_create_args_t cfg = {
        .callback = tick, .arg = xTaskGetCurrentTaskHandle(),
        .dispatch_method = ESP_TIMER_TASK, .name = "reloj"
    };
    ESP_ERROR_CHECK(esp_timer_create(&cfg, &timer));
    int64_t last = esp_timer_get_time();
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 1000000));
    for (;;) {
        unsigned n = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        int64_t now = esp_timer_get_time();
        printf("avisos=%u intervalo_ms=%lld\n", n, (now - last) / 1000);
        last = now;
    }
}
