#include <stdio.h>
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    printf("Arranque, despertar por temporizador=%d\n",
           esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER);
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(5000000ULL));
#ifdef LIGHT_SLEEP
    for (unsigned i = 1; ; ++i) {
        ESP_ERROR_CHECK(esp_light_sleep_start());
        printf("Reanudación %u, causa=%d\n", i, esp_sleep_get_wakeup_cause());
        ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(5000000ULL));
    }
#else
    esp_deep_sleep_start();
#endif
}
