#include "sht.h"
#include <stdio.h>
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t sht;

static esp_err_t command(uint16_t code)
{
    uint8_t bytes[] = {code >> 8, code & 0xff};
    return i2c_master_transmit(sht, bytes, 2, 50);
}

// SHTC3: cada palabra de 16 bits incluye su propio CRC-8.
static bool valid(const uint8_t *word)
{
    uint8_t crc = 0xff;
    for (int i = 0; i < 2; ++i) {
        crc ^= word[i];
        for (int j = 0; j < 8; ++j)
            crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
    return crc == word[2];
}

esp_err_t sht_read(float *temperature, float *humidity)
{
    uint8_t data[6];
    esp_err_t rc = command(0x3517); // despertar
    if (rc) return rc;
    vTaskDelay(2);
    rc = command(0x609c); // bajo consumo, temperatura primero, sin clock stretching
    if (!rc) {
        vTaskDelay(pdMS_TO_TICKS(2) + 2);
        rc = i2c_master_receive(sht, data, sizeof(data), 50);
    }
    esp_err_t sleep_rc = command(0xb098);
    if (rc) return rc;
    if (sleep_rc) return sleep_rc;
    if (!valid(data) || !valid(data + 3)) return ESP_ERR_INVALID_CRC;
    double t = -45 + 175.0 * ((data[0] << 8) | data[1]) / 65536;
    double h = 100.0 * ((data[3] << 8) | data[4]) / 65536;
    *temperature = t;
    *humidity = h;
    return ESP_OK;
}

void sht_init(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = 21, .scl_io_num = 22,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7
    };
    i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x70,
        .scl_speed_hz = 100000
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &bus));
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev, &sht));
}
