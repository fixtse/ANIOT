#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sht.h"

void app_main(void)
{
    sht_init();
    for (;;) {
        float t, h;
        esp_err_t rc = sht_read(&t, &h);
        if (rc) printf("SHTC3: %s\n", esp_err_to_name(rc));
        else printf("T=%.2f C HR=%.2f %%\n", t, h);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
