#include "sharp_sensor.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"

#define SENSOR_CHANNEL ADC_CHANNEL_6  // GPIO34 del ESP32
#define SENSOR_ATTENUATION ADC_ATTEN_DB_12
#define SAMPLE_PERIOD_US 1000000

ESP_EVENT_DEFINE_BASE(SHARP_SENSOR_EVENT);

static const char *TAG = "sharp_sensor";
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration;
static esp_timer_handle_t timer;
static portMUX_TYPE measurement_lock = portMUX_INITIALIZER_UNLOCKED;
static esp_err_t latest_status = ESP_ERR_INVALID_STATE;
static float latest_distance_cm;
static int latest_adc_mv;

static void sample_sensor(void *arg)
{
    // 1. Lee el ADC N veces y calcula la media
    int sum = 0;
    for (int i = 0; i < CONFIG_SHARP_ADC_SAMPLES; ++i) {
        int raw;
        ESP_RETURN_VOID_ON_ERROR(adc_oneshot_read(adc, SENSOR_CHANNEL, &raw),
                                 TAG, "Error al leer el ADC");
        sum += raw;
    }
    const int mean = (sum + CONFIG_SHARP_ADC_SAMPLES / 2) / CONFIG_SHARP_ADC_SAMPLES;

    // 2. Convierte la media digital en milivoltios con la calibración del ESP32.
    int adc_mv;
    ESP_RETURN_VOID_ON_ERROR(adc_cali_raw_to_voltage(calibration, mean, &adc_mv),
                             TAG, "Error al convertir la lectura a milivoltios");

    // 3. Estima la distancia interpolando 1/distancia entre 4 y 30 cm.

    esp_err_t status = ESP_ERR_NOT_FOUND;
    float distance_cm = 0.0f;
    if (adc_mv >= SHARP_ADC_MV_AT_30_CM && adc_mv <= SHARP_ADC_MV_AT_4_CM) {
        const float fraction = (float)(adc_mv - SHARP_ADC_MV_AT_30_CM) /
                               (SHARP_ADC_MV_AT_4_CM - SHARP_ADC_MV_AT_30_CM);
        const float inverse_cm = 1.0f / 30.0f + fraction * (1.0f / 4.0f - 1.0f / 30.0f);
        distance_cm = 1.0f / inverse_cm;
        status = ESP_OK;
    }

    // 4. Guarda el resultado antes de avisar al programa principal.
    // El bloqueo protege la lectura desde la tarea del bucle de eventos.
    portENTER_CRITICAL(&measurement_lock);
    latest_status = status;
    latest_distance_cm = distance_cm;
    latest_adc_mv = adc_mv;
    portEXIT_CRITICAL(&measurement_lock);

    ESP_RETURN_VOID_ON_ERROR(esp_event_post(SHARP_SENSOR_EVENT, SHARP_SENSOR_NEW_MEASUREMENT,
                                            NULL, 0, 0),
                             TAG, "Error al publicar el evento de medida");
}

esp_err_t sharp_sensor_init(void)
{
    ESP_RETURN_ON_FALSE(timer == NULL, ESP_ERR_INVALID_STATE, TAG, "El sensor ya está configurado");

    // 1. Configura ADC1 en modo one-shot y prepara GPIO34 a 12 bits.
    const adc_oneshot_unit_init_cfg_t unit_config = {.unit_id = ADC_UNIT_1};
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_config, &adc), TAG, "Error al crear ADC1");

    esp_err_t ret;
    const adc_oneshot_chan_cfg_t channel_config = {
        .atten = SENSOR_ATTENUATION,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_GOTO_ON_ERROR(adc_oneshot_config_channel(adc, SENSOR_CHANNEL, &channel_config),
                      release_adc, TAG, "Error al configurar GPIO34");

    // 2. Prepara la conversión calibrada a mV. Usa 1100 mV si falta la referencia de fábrica.
    const adc_cali_line_fitting_config_t calibration_config = {
        .unit_id = ADC_UNIT_1,
        .atten = SENSOR_ATTENUATION,
        .bitwidth = ADC_BITWIDTH_12,
        .default_vref = 1100,
    };
    ESP_GOTO_ON_ERROR(adc_cali_create_scheme_line_fitting(&calibration_config, &calibration),
                      release_adc, TAG, "Error al calibrar ADC1");

    // 3. Crea el temporizador. La función de muestreo se ejecutará en una tarea.
    const esp_timer_create_args_t timer_config = {
        .callback = sample_sensor,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "sharp_sensor",
        .skip_unhandled_events = true,
    };
    ESP_GOTO_ON_ERROR(esp_timer_create(&timer_config, &timer),
                      release_calibration, TAG, "Error al crear el temporizador");
    return ESP_OK;

    // Si falla la configuración, libera los recursos que ya se habían creado.
release_calibration:
    ESP_ERROR_CHECK_WITHOUT_ABORT(adc_cali_delete_scheme_line_fitting(calibration));
release_adc:
    ESP_ERROR_CHECK_WITHOUT_ABORT(adc_oneshot_del_unit(adc));
    return ret;
}

esp_err_t sharp_sensor_start(void)
{
    ESP_RETURN_ON_FALSE(timer != NULL, ESP_ERR_INVALID_STATE, TAG, "Configura el sensor primero");
    // Toma la primera medida al cabo de un segundo y repite cada segundo.
    ESP_RETURN_ON_ERROR(esp_timer_start_periodic(timer, SAMPLE_PERIOD_US),
                        TAG, "Error al arrancar el temporizador de muestreo");
    return ESP_OK;
}

esp_err_t sharp_sensor_stop(void)
{
    ESP_RETURN_ON_FALSE(timer != NULL, ESP_ERR_INVALID_STATE, TAG, "Configura el sensor primero");
    // Espera a que termine una posible medida en curso.
    ESP_RETURN_ON_ERROR(esp_timer_stop_blocking(timer, portMAX_DELAY),
                        TAG, "Error al detener el temporizador de muestreo");
    return ESP_OK;
}

esp_err_t sharp_sensor_get_distance(float *distance_cm, int *adc_mv)
{
    if (distance_cm == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    // Lee el estado, la distancia y la tensión de la misma medida.
    portENTER_CRITICAL(&measurement_lock);
    const esp_err_t status = latest_status;
    if (status == ESP_OK) {
        *distance_cm = latest_distance_cm;
    }
    if (adc_mv != NULL && (status == ESP_OK || status == ESP_ERR_NOT_FOUND)) {
        *adc_mv = latest_adc_mv;
    }
    portEXIT_CRITICAL(&measurement_lock);
    return status;
}
