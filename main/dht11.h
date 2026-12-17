#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float temperature_c;
    float humidity_pct;
} dht11_data_t;

esp_err_t dht11_init(gpio_num_t pin);

// DHT11 butuh jeda minimal 2 detik antar baca
esp_err_t dht11_read(gpio_num_t pin, dht11_data_t *out_data);

#ifdef __cplusplus
}
#endif
