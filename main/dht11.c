#include "dht11.h"

#include <stdint.h>

#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static int wait_for_level(gpio_num_t pin, int expected_level, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) != expected_level) {
        int elapsed = (int)(esp_timer_get_time() - start);
        if (elapsed > timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - start);
}

esp_err_t dht11_init(gpio_num_t pin)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << pin),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        return err;
    }
    gpio_set_level(pin, 1);
    return ESP_OK;
}

esp_err_t dht11_read(gpio_num_t pin, dht11_data_t *out_data)
{
    if (out_data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t raw[5] = {0};

    // Host start signal: pull LOW for >= 18 ms (yield via RTOS delay)
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_set_level(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    // Critical section for microsecond-sensitive handshake and 40-bit readout
    taskENTER_CRITICAL(&s_dht_mux);

    // Pull HIGH for 30 us, then release bus to input (with pull-up)
    gpio_set_level(pin, 1);
    esp_rom_delay_us(30);
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);

    // DHT11 response: ~80 us LOW, then ~80 us HIGH, then LOW to start bit 0
    if (wait_for_level(pin, 0, 100) < 0 ||
        wait_for_level(pin, 1, 100) < 0 ||
        wait_for_level(pin, 0, 100) < 0) {
        taskEXIT_CRITICAL(&s_dht_mux);
        return ESP_ERR_TIMEOUT;
    }

    // Read 40 bits (MSB first)
    for (int i = 0; i < 40; i++) {
        // Each bit starts with ~50 us LOW
        if (wait_for_level(pin, 1, 80) < 0) {
            taskEXIT_CRITICAL(&s_dht_mux);
            return ESP_ERR_TIMEOUT;
        }
        // Measure HIGH pulse width: ~26-28 us = '0', ~70 us = '1'
        int high_us = wait_for_level(pin, 0, 100);
        if (high_us < 0) {
            taskEXIT_CRITICAL(&s_dht_mux);
            return ESP_ERR_TIMEOUT;
        }

        raw[i / 8] <<= 1;
        if (high_us > 45) {
            raw[i / 8] |= 1;
        }
    }

    taskEXIT_CRITICAL(&s_dht_mux);

    // Restore idle HIGH state
    gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_level(pin, 1);

    uint8_t checksum = (uint8_t)((raw[0] + raw[1] + raw[2] + raw[3]) & 0xFF);
    if (checksum != raw[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    out_data->humidity_pct = (float)raw[0] + (float)raw[1] * 0.1f;

    float temp = (float)raw[2] + (float)(raw[3] & 0x7F) * 0.1f;
    if (raw[3] & 0x80) {
        temp = -temp;
    }
    out_data->temperature_c = temp;

    return ESP_OK;
}
