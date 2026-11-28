idf_component_register(SRCS "sharp_sensor.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_event
                       PRIV_REQUIRES esp_adc esp_timer)
