#include <stdbool.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "dht11.h"
#include "ssd1306.h"

// ============================================================================
// Pin & Hardware Configuration (adjust to match your ESP32-S3 wiring)
// ============================================================================
#define DHT11_GPIO              GPIO_NUM_4
#define BUTTON_GPIO             GPIO_NUM_5   // Wire button between BUTTON_GPIO and 3.3V (internal pulldown)

#define OLED_I2C_PORT           I2C_NUM_0
#define OLED_I2C_SDA_GPIO       GPIO_NUM_8
#define OLED_I2C_SCL_GPIO       GPIO_NUM_9
#define OLED_I2C_ADDR           0x3C
#define OLED_I2C_FREQ_HZ        400000

// Timing Configuration
#define DHT11_READ_INTERVAL_MS  2000
#define BUTTON_DEBOUNCE_MS      50

static const char *TAG = "fp_embed";

typedef struct {
    dht11_data_t data;
    esp_err_t status;
} sensor_msg_t;

static QueueHandle_t s_sensor_queue = NULL;
static TaskHandle_t s_button_task_handle = NULL;

// ============================================================================
// Button ISR (rising edge, because internal pulldown keeps idle state LOW)
// ============================================================================
static void IRAM_ATTR button_isr_handler(void *arg)
{
    BaseType_t higher_priority_task_woken = pdFALSE;
    if (s_button_task_handle != NULL) {
        vTaskNotifyGiveFromISR(s_button_task_handle, &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }
}

// ============================================================================
// Task 1: Read DHT11 sensor periodically and publish to FreeRTOS queue
// ============================================================================
static void dht11_task(void *pvParameters)
{
    ESP_ERROR_CHECK(dht11_init(DHT11_GPIO));
    // DHT11 needs ~1 second after power-on to stabilize
    vTaskDelay(pdMS_TO_TICKS(1000));

    while (1) {
        sensor_msg_t msg = {0};
        msg.status = dht11_read(DHT11_GPIO, &msg.data);

        if (msg.status == ESP_OK) {
            ESP_LOGI(TAG, "DHT11 -> Temp: %.1f C, Humidity: %.1f %%",
                     msg.data.temperature_c, msg.data.humidity_pct);
        } else {
            ESP_LOGW(TAG, "DHT11 read failed: %s", esp_err_to_name(msg.status));
        }

        // Overwrite length-1 queue so OLED task always gets the latest sample
        xQueueOverwrite(s_sensor_queue, &msg);

        vTaskDelay(pdMS_TO_TICKS(DHT11_READ_INTERVAL_MS));
    }
}

// ============================================================================
// Task 2: Receive sensor data from queue and update SSD1306 OLED over I2C
// ============================================================================
static void oled_task(void *pvParameters)
{
    ssd1306_t oled;
    esp_err_t err = ssd1306_init(&oled,
                                 OLED_I2C_PORT,
                                 OLED_I2C_SDA_GPIO,
                                 OLED_I2C_SCL_GPIO,
                                 OLED_I2C_ADDR,
                                 OLED_I2C_FREQ_HZ);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SSD1306 init failed: %s", esp_err_to_name(err));
        vTaskDelete(NULL);
        return;
    }

    // Initial splash screen
    ssd1306_clear(&oled);
    ssd1306_draw_string(&oled, 16, 0, "DHT11 MONITOR", 1);
    ssd1306_draw_hline(&oled, 11);
    ssd1306_draw_string(&oled, 10, 3, "Reading...", 2);
    ssd1306_flush(&oled);

    sensor_msg_t msg;
    char line[24];

    while (1) {
        if (xQueueReceive(s_sensor_queue, &msg, portMAX_DELAY) == pdTRUE) {
            ssd1306_clear(&oled);
            ssd1306_draw_string(&oled, 16, 0, "DHT11 MONITOR", 1);
            ssd1306_draw_hline(&oled, 11);

            if (msg.status == ESP_OK) {
                snprintf(line, sizeof(line), "T:%.1f%cC",
                         msg.data.temperature_c, SSD1306_DEG_SYM);
                ssd1306_draw_string(&oled, 4, 2, line, 2);

                snprintf(line, sizeof(line), "H:%.1f%%", msg.data.humidity_pct);
                ssd1306_draw_string(&oled, 4, 5, line, 2);
            } else {
                ssd1306_draw_string(&oled, 8, 3, "Sensor", 2);
                ssd1306_draw_string(&oled, 8, 5, "Error!", 2);
            }

            err = ssd1306_flush(&oled);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "SSD1306 flush failed: %s", esp_err_to_name(err));
            }
        }
    }
}

// ============================================================================
// Task 3: Handle button press (internal pulldown) and print to serial monitor
// ============================================================================
static void button_task(void *pvParameters)
{
    gpio_config_t btn_cfg = {
        .pin_bit_mask = (1ULL << BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE, // Internal pulldown enabled
        .intr_type = GPIO_INTR_POSEDGE,       // Trigger when pressed (LOW -> HIGH)
    };
    ESP_ERROR_CHECK(gpio_config(&btn_cfg));

    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }
    ESP_ERROR_CHECK(gpio_isr_handler_add(BUTTON_GPIO, button_isr_handler, NULL));

    uint32_t press_count = 0;
    ESP_LOGI(TAG, "Button task ready on GPIO %d (internal pulldown)", BUTTON_GPIO);

    while (1) {
        // Wait for rising-edge notification from ISR
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Software debounce
        vTaskDelay(pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS));
        if (gpio_get_level(BUTTON_GPIO) == 1) {
            press_count++;
            ESP_LOGI(TAG, "Button PRESSED! (GPIO %d = HIGH, count = %lu)",
                     BUTTON_GPIO, (unsigned long)press_count);

            // Wait until button is released to avoid duplicate triggers
            while (gpio_get_level(BUTTON_GPIO) == 1) {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            ESP_LOGI(TAG, "Button RELEASED (GPIO %d = LOW)", BUTTON_GPIO);
        }

        // Clear any bounce notifications accumulated during debounce/hold
        ulTaskNotifyTake(pdTRUE, 0);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting DHT11 + SSD1306 OLED + Button (FreeRTOS) app");

    s_sensor_queue = xQueueCreate(1, sizeof(sensor_msg_t));
    if (s_sensor_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create sensor queue");
        return;
    }

    xTaskCreate(dht11_task,  "dht11_task",  3072, NULL, 5, NULL);
    xTaskCreate(oled_task,   "oled_task",   4096, NULL, 4, NULL);
    xTaskCreate(button_task, "button_task", 3072, NULL, 6, &s_button_task_handle);
}
