// FP Sistem Tertanam, alternatif E: termometer tampil saat ditekan
// Abrar Rafi Dwianto (5024241046)
// Yuke Brilliant Hestiavin (5024241016)

#include <stdio.h>

#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dht11.h"
#include "ssd1306.h"

// 1 = pakai light sleep + deep sleep, 0 = tanpa sleep (buat pembanding arus)
#define PAKAI_SLEEP         1

#define DHT11_GPIO          GPIO_NUM_4
#define BUTTON_GPIO         GPIO_NUM_5   // harus pin RTC (0-21) biar bisa jadi sumber wakeup

#define OLED_I2C_PORT       I2C_NUM_0
#define OLED_SDA_GPIO       GPIO_NUM_8
#define OLED_SCL_GPIO       GPIO_NUM_9
#define OLED_ADDR           0x3C
#define OLED_FREQ_HZ        400000

#define JEDA_AWAL_MS        1000
#define JEDA_BACA_MS        5000         // DHT11 minimal 2 detik, dibuat 5 biar multimeter sempat stabil
#define JUMLAH_BACA         5

static const char *TAG = "fp_embed";

RTC_DATA_ATTR static uint32_t jumlah_bangun = 0;
static int64_t t_fase;

static void fase(const char *nama)
{
    int64_t now = esp_timer_get_time();
    ESP_LOGI(TAG, "[FASE] %s (fase sebelumnya %lld ms)", nama, (now - t_fase) / 1000);
    t_fase = now;
}

static void tunggu_ms(uint32_t ms)
{
#if PAKAI_SLEEP
    fase("LIGHT SLEEP");
    uart_wait_tx_idle_polling(CONFIG_ESP_CONSOLE_UART_NUM);  // biar log tidak kepotong
    esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000);
    esp_light_sleep_start();
    fase("AKTIF");
#else
    vTaskDelay(pdMS_TO_TICKS(ms));
#endif
}

static void tampilkan(ssd1306_t *oled, esp_err_t status, dht11_data_t *data)
{
    char buf[16];

    ssd1306_clear(oled);
    ssd1306_draw_string(oled, 16, 0, "DHT11 MONITOR", 1);
    ssd1306_draw_hline(oled, 11);

    if (status == ESP_OK) {
        snprintf(buf, sizeof(buf), "T:%.1f%cC", data->temperature_c, SSD1306_DEG_SYM);
        ssd1306_draw_string(oled, 4, 2, buf, 2);
        snprintf(buf, sizeof(buf), "H:%.1f%%", data->humidity_pct);
        ssd1306_draw_string(oled, 4, 5, buf, 2);
    } else {
        ssd1306_draw_string(oled, 8, 3, "Sensor", 2);
        ssd1306_draw_string(oled, 8, 5, "Error!", 2);
    }

    if (ssd1306_flush(oled) != ESP_OK) {
        ESP_LOGE(TAG, "flush OLED gagal");
    }
}

static void tunggu_tombol(void)
{
    // kalau tombol belum dilepas, ext0 bakal langsung bangun lagi
    while (gpio_get_level(BUTTON_GPIO) == 1) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }

#if PAKAI_SLEEP
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_sleep_enable_ext0_wakeup(BUTTON_GPIO, 1);
    rtc_gpio_pullup_dis(BUTTON_GPIO);
    rtc_gpio_pulldown_en(BUTTON_GPIO);

    fase("DEEP SLEEP");
    uart_wait_tx_idle_polling(CONFIG_ESP_CONSOLE_UART_NUM);
    esp_deep_sleep_start();
#else
    fase("IDLE (tanpa sleep)");
    while (gpio_get_level(BUTTON_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    esp_restart();  // biar alurnya sama dengan bangun dari deep sleep
#endif
}

void app_main(void)
{
    t_fase = esp_timer_get_time();
    jumlah_bangun++;

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
        ESP_LOGI(TAG, "bangun dari tombol, ke-%lu", (unsigned long)jumlah_bangun);
    } else {
        ESP_LOGI(TAG, "power on / reset");
    }
    fase("AKTIF");

    gpio_config_t btn = {
        .pin_bit_mask = 1ULL << BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    gpio_config(&btn);

    ESP_ERROR_CHECK(dht11_init(DHT11_GPIO));

    ssd1306_t oled;
    esp_err_t err = ssd1306_init(&oled, OLED_I2C_PORT, OLED_SDA_GPIO, OLED_SCL_GPIO,
                                 OLED_ADDR, OLED_FREQ_HZ);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "init OLED gagal: %s", esp_err_to_name(err));
        tunggu_tombol();
    }

    ssd1306_draw_string(&oled, 16, 0, "DHT11 MONITOR", 1);
    ssd1306_draw_hline(&oled, 11);
    ssd1306_draw_string(&oled, 10, 3, "Reading...", 2);
    ssd1306_flush(&oled);

    dht11_data_t data;
    for (int i = 0; i < JUMLAH_BACA; i++) {
        tunggu_ms(i == 0 ? JEDA_AWAL_MS : JEDA_BACA_MS);

        err = dht11_read(DHT11_GPIO, &data);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "suhu %.1f C, kelembapan %.1f %%", data.temperature_c, data.humidity_pct);
        } else {
            ESP_LOGW(TAG, "baca DHT11 gagal: %s", esp_err_to_name(err));
        }
        tampilkan(&oled, err, &data);
    }

    ssd1306_set_display(&oled, false);
    tunggu_tombol();
}
