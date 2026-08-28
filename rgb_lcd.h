#ifndef RGB_LCD_1602_H
#define RGB_LCD_1602_H

#include <stdint.h>
#include <zephyr/device.h>

// Small struct with the addresses and registers used by the LCD
typedef struct {
    uint8_t lcd_addr;
    uint8_t rgb_addr;
    uint8_t reg_red;
    uint8_t reg_green;
    uint8_t reg_blue;
    uint8_t control;
    struct device *dev;
} rgb_lcd_1602_t;

int rgb_lcd_1602_init(rgb_lcd_1602_t *lcd,
                      const struct device *device,
                      uint8_t rgb_addr);
int rgb_lcd_1602_clear(const rgb_lcd_1602_t *lcd);
int rgb_lcd_1602_set_cursor(const rgb_lcd_1602_t *lcd, uint8_t col, uint8_t row);
int rgb_lcd_1602_write_char(const rgb_lcd_1602_t *lcd, uint8_t data);
int rgb_lcd_1602_set_rgb(const rgb_lcd_1602_t *lcd,
                         uint8_t r, uint8_t g, uint8_t b);

#endif
