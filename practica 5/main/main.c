#include "esp_log.h"
#include "sharp_sensor.h"

static const char *TAG = "practica5";

static void show_distance(void *arg, esp_event_base_t base, int32_t id, void *event_data)
{
    // Cuando llega el evento, pide al componente la última distancia.
    float distance_cm;
    int adc_mv;
    const esp_err_t err = sharp_sensor_get_distance(&distance_cm, &adc_mv);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Distancia estimada: %.2f cm (GPIO34: %d mV)", distance_cm, adc_mv);
    } else if (err == ESP_ERR_NOT_FOUND) {
        // Muestra la tensión real para poder ajustar los límites del montaje.
        ESP_LOGW(TAG, "GPIO34: %d mV. Intervalo calibrado: %d a %d mV (4 a 30 cm)",
                 adc_mv, SHARP_ADC_MV_AT_30_CM, SHARP_ADC_MV_AT_4_CM);
    } else {
        ESP_LOGE(TAG, "Error al obtener la distancia: %s", esp_err_to_name(err));
    }
}

void app_main(void)
{
    // 1. Crea el bucle de eventos donde el sensor publicará sus avisos.
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 2. Configura el sensor y registra la función que muestra la distancia.
    ESP_ERROR_CHECK(sharp_sensor_init());
    ESP_ERROR_CHECK(esp_event_handler_register(SHARP_SENSOR_EVENT, SHARP_SENSOR_NEW_MEASUREMENT,
                                               show_distance, NULL));

    // 3. Arranca las medidas. El temporizador y el bucle de eventos siguen
    // funcionando cuando termina app_main.
    ESP_ERROR_CHECK(sharp_sensor_start());
}
