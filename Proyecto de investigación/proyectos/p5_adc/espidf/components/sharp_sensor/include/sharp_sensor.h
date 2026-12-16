#pragma once

#include "esp_err.h"
#include "esp_event.h"

#define SHARP_ADC_MV_AT_4_CM 1325
#define SHARP_ADC_MV_AT_30_CM 200

ESP_EVENT_DECLARE_BASE(SHARP_SENSOR_EVENT);

enum {
    SHARP_SENSOR_NEW_MEASUREMENT,
};

// Crea el ADC calibrado y el temporizador. Antes de arrancar, crea el bucle
// de eventos por defecto. Llama a init, start y stop desde la misma tarea.
esp_err_t sharp_sensor_init(void);
esp_err_t sharp_sensor_start(void);
esp_err_t sharp_sensor_stop(void);

// Devuelve ESP_ERR_INVALID_STATE antes de la primera medida y
// ESP_ERR_NOT_FOUND si la última tensión queda fuera del intervalo calibrado.
esp_err_t sharp_sensor_get_distance(float *distance_cm, int *adc_mv);
