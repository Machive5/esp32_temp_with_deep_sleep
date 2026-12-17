#pragma once

#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SSD1306_WIDTH   128
#define SSD1306_HEIGHT  64
#define SSD1306_PAGES   (SSD1306_HEIGHT / 8)
#define SSD1306_DEG_SYM '\x7F'

typedef struct {
    i2c_master_bus_handle_t bus_handle;
    i2c_master_dev_handle_t dev_handle;
    uint8_t buffer[SSD1306_WIDTH * SSD1306_PAGES];
} ssd1306_t;

esp_err_t ssd1306_init(ssd1306_t *dev,
                       i2c_port_num_t port,
                       gpio_num_t sda_pin,
                       gpio_num_t scl_pin,
                       uint8_t i2c_addr,
                       uint32_t clk_speed_hz);

void ssd1306_clear(ssd1306_t *dev);

void ssd1306_set_pixel(ssd1306_t *dev, int x, int y, bool on);

void ssd1306_draw_hline(ssd1306_t *dev, int y);

// page 0-7, scale 1 = 6x8, scale 2 = 12x16
void ssd1306_draw_string(ssd1306_t *dev, int x, int page, const char *text, uint8_t scale);

esp_err_t ssd1306_flush(ssd1306_t *dev);

esp_err_t ssd1306_set_display(ssd1306_t *dev, bool on);

#ifdef __cplusplus
}
#endif
