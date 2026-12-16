#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>

void app_main(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_25, GPIO_MODE_OUTPUT));
    for (int on = 1; ; on ^= 1) {
        ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_25, on));
        printf("LED=%d\n", on);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
