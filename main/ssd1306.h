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

/**
 * @brief Initialize I2C master bus and SSD1306 128x64 OLED display.
 */
esp_err_t ssd1306_init(ssd1306_t *dev,
                       i2c_port_num_t port,
                       gpio_num_t sda_pin,
                       gpio_num_t scl_pin,
                       uint8_t i2c_addr,
                       uint32_t clk_speed_hz);

/**
 * @brief Clear the internal framebuffer.
 */
void ssd1306_clear(ssd1306_t *dev);

/**
 * @brief Draw a single pixel at (x, y).
 */
void ssd1306_set_pixel(ssd1306_t *dev, int x, int y, bool on);

/**
 * @brief Draw a horizontal line across the display at row y.
 */
void ssd1306_draw_hline(ssd1306_t *dev, int y);

/**
 * @brief Draw an ASCII string starting at pixel column x and page (0..7).
 *
 * @param scale 1 for 6x8 text (1 page tall), 2 for 12x16 text (2 pages tall).
 *              Use SSD1306_DEG_SYM ('\x7F') for a degree symbol.
 */
void ssd1306_draw_string(ssd1306_t *dev, int x, int page, const char *text, uint8_t scale);

/**
 * @brief Push the internal framebuffer to the SSD1306 over I2C.
 */
esp_err_t ssd1306_flush(ssd1306_t *dev);

#ifdef __cplusplus
}
#endif
