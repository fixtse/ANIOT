#include "sht.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

typedef struct { float temperature, humidity; } sample_t;
static QueueHandle_t q;

static void producer(void *arg)
{
    sht_init();
    for (;;) {
        sample_t s;
        esp_err_t rc = sht_read(&s.temperature, &s.humidity);
        if (rc) printf("SHTC3: %s\n", esp_err_to_name(rc));
        else xQueueSend(q, &s, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void app_main(void)
{
    q = xQueueCreate(5, sizeof(sample_t));
    if (!q || xTaskCreate(producer, "producer", 3072, NULL, 5, NULL) != pdPASS) {
        printf("Error creando cola o tarea\n");
        return;
    }
    sample_t s;
    for (;;) {
        if (xQueueReceive(q, &s, portMAX_DELAY) == pdPASS)
            printf("T=%.1f C HR=%.1f %%\n", s.temperature, s.humidity);
    }
}
