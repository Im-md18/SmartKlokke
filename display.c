#include "display.h"
#include "rgb_lcd.h"
#include <string.h>
#include <zephyr/sys/printk.h>

static rgb_lcd_1602_t lcd;

int display_init(const struct device *i2c_dev)
{
    int ret = rgb_lcd_1602_init(&lcd, i2c_dev, 0x2D);
    if (ret != 0) {
        printk("display: init failed (%d)\n", ret);
    }
    return ret;
}

void display_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    rgb_lcd_1602_set_rgb(&lcd, r, g, b);
}

// Print exactly 16 characters and fill the rest with spaces
static void print_line(int row, const char *text)
{
    size_t len = strlen(text);

    rgb_lcd_1602_set_cursor(&lcd, 0, row);

    for (int i = 0; i < 16; i++) {
        char c = ' ';
        if ((size_t)i < len) {
            c = text[i];
        }
        rgb_lcd_1602_write_char(&lcd, (uint8_t)c);
    }
}

// Main helper used by the app to write both LCD lines
void display_print_2(const char *line1, const char *line2)
{
    print_line(0, line1);
    print_line(1, line2);
}
