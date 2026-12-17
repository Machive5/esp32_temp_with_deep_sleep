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

/**
 * @brief Initialize GPIO for DHT11 sensor.
 */
esp_err_t dht11_init(gpio_num_t pin);

/**
 * @brief Read temperature and humidity from DHT11 sensor.
 *
 * Uses FreeRTOS delay for the 20 ms start pulse and a short critical section
 * (~4 ms) during bit timing so interrupts do not corrupt the readout.
 * Note: DHT11 requires at least 1-2 seconds between consecutive reads.
 */
esp_err_t dht11_read(gpio_num_t pin, dht11_data_t *out_data);

#ifdef __cplusplus
}
#endif
