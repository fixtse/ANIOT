#include "esp_check.h"
#include <stdio.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_https_ota.h"
#include "esp_ota_ops.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

static EventGroupHandle_t events;
static void got_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    xEventGroupSetBits(events, BIT0);
}

static esp_err_t connect_wifi(void)
{
    if (!strlen(CONFIG_ANIOT_SSID)) return ESP_ERR_INVALID_ARG;
    ESP_RETURN_ON_ERROR(nvs_flash_init(), "OTA", "NVS");
    ESP_RETURN_ON_ERROR(esp_netif_init(), "OTA", "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), "OTA", "events");
    events = xEventGroupCreate();
    if (!events || !esp_netif_create_default_wifi_sta()) return ESP_ERR_NO_MEM;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), "OTA", "WiFi");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                  got_ip, NULL), "OTA", "IP");
    wifi_config_t cfg = {.sta = {.ssid = CONFIG_ANIOT_SSID,
                                 .password = CONFIG_ANIOT_PASSWORD}};
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), "OTA", "RAM");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), "OTA", "STA");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &cfg), "OTA", "config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), "OTA", "start");
    ESP_RETURN_ON_ERROR(esp_wifi_connect(), "OTA", "connect");
    return (xEventGroupWaitBits(events, BIT0, pdFALSE, pdTRUE, pdMS_TO_TICKS(25000))
            & BIT0) ? ESP_OK : ESP_ERR_TIMEOUT;
}

static esp_err_t update(void)
{
    esp_http_client_config_t http = {
        .url = CONFIG_ANIOT_URL, .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000, .keep_alive_enable = true
    };
    esp_https_ota_config_t cfg = {.http_config = &http};
    esp_https_ota_handle_t handle;
    esp_err_t rc = esp_https_ota_begin(&cfg, &handle);
    if (rc) return rc;
    esp_app_desc_t next;
    const esp_app_desc_t *current = esp_app_get_description();
    rc = esp_https_ota_get_img_desc(handle, &next);
    if (!rc && (strncmp(next.project_name, current->project_name, sizeof(next.project_name))
                || !strncmp(next.version, current->version, sizeof(next.version)))) {
        printf("Proyecto diferente o misma versión\n");
        rc = ESP_ERR_INVALID_VERSION;
    }
    while (!rc) {
        rc = esp_https_ota_perform(handle);
        if (rc != ESP_ERR_HTTPS_OTA_IN_PROGRESS) break;
        rc = ESP_OK;
    }
    if (rc || !esp_https_ota_is_complete_data_received(handle)) {
        esp_https_ota_abort(handle);
        return rc ? rc : ESP_FAIL;
    }
    return esp_https_ota_finish(handle);
}

void app_main(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    bool trial = esp_ota_get_state_partition(running, &state) == ESP_OK &&
                 state == ESP_OTA_IMG_PENDING_VERIFY;
    printf("ANIOT %s partición=%s prueba=%d\n", esp_app_get_description()->version,
           running->label, trial);
    esp_err_t rc = connect_wifi();
    if (trial) {
#ifdef CONFIG_ANIOT_FAIL_TRIAL
        rc = ESP_FAIL;
#endif
        if (rc) {
            printf("Autodiagnóstico fallido, solicitando reversión\n");
            ESP_ERROR_CHECK(esp_ota_mark_app_invalid_rollback_and_reboot());
            return;
        }
        ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
        printf("Imagen confirmada\n");
    }
    if (rc || strncmp(CONFIG_ANIOT_URL, "https://", 8)) {
        printf("Revisar ANIOT OTA en menuconfig o conexión WiFi: %s\n", esp_err_to_name(rc));
        return;
    }
    // El operador inicia una sola descarga para evitar reintentos tras un rollback.
    printf("Escribe u y pulsa Intro para actualizar\n");
    while (getchar() != 'u') {
        clearerr(stdin);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    rc = update();
    if (!rc) esp_restart();
    printf("Actualización cancelada: %s\n", esp_err_to_name(rc));
}
