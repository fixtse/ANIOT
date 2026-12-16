#pragma once
#include "esp_err.h"
void sht_init(void);
esp_err_t sht_read(float *temperature, float *humidity);
