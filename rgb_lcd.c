#include "rgb_lcd.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>
#include <errno.h>

#define LCD_ADDRESS        (0x7c >> 1)

#define LCD_COMMAND        0x80
#define LCD_DATA           0x40

#define LCD_CLEARDISPLAY   0x01
#define LCD_ENTRYMODESET   0x04
#define LCD_DISPLAYCONTROL 0x08
#define LCD_FUNCTIONSET    0x20

#define LCD_DISPLAYON      0x04
#define LCD_CURSOROFF      0x00
#define LCD_BLINKOFF       0x00
#define LCD_4BITMODE       0x00
#define LCD_2LINE          0x08
#define LCD_5x8DOTS        0x00

#define REG_MODE1          0x00
#define REG_MODE2          0x01
#define REG_OUTPUT         0x08

/* Send one command byte to the LCD controller. */
static int lcd_send_cmd(const rgb_lcd_1602_t *lcd, uint8_t cmd)
{
    const uint8_t buf[2] = {LCD_COMMAND, cmd};
    return i2c_write(lcd->dev, buf, sizeof(buf), lcd->lcd_addr);
}

static int rgb_reg_write(const rgb_lcd_1602_t *lcd, uint8_t reg, uint8_t data)
{
    const uint8_t buf[2] = {reg, data};
    return i2c_write(lcd->dev, buf, sizeof(buf), lcd->rgb_addr);
}

// Different LCD boards can use different RGB chips, so we handle the common ones
static int rgb_chip_init(const rgb_lcd_1602_t *lcd)
{
    int ret = 0;

    if (lcd->rgb_addr == 0x2D) {
        ret |= rgb_reg_write(lcd, REG_MODE1, 0x00);
        ret |= rgb_reg_write(lcd, REG_MODE2, 0x00);
        ret |= rgb_reg_write(lcd, REG_OUTPUT, 0xFF);
    } else if (lcd->rgb_addr == 0x6B) {
        ret |= rgb_reg_write(lcd, 0x2F, 0x00);
        k_msleep(2);
        ret |= rgb_reg_write(lcd, REG_MODE1, 0x00);
        ret |= rgb_reg_write(lcd, REG_MODE2, 0x20);
        ret |= rgb_reg_write(lcd, REG_OUTPUT, 0xFF);
    } else {
        ret |= rgb_reg_write(lcd, REG_MODE1, 0x00);
        ret |= rgb_reg_write(lcd, REG_OUTPUT, 0xFF);
        ret |= rgb_reg_write(lcd, REG_MODE2, 0x20);
    }

    if (ret != 0) {
        printk("rgb_lcd: RGB init error %d\n", ret);
    }

    return ret;
}

// Choose which registers control red, green and blue
static void choose_rgb_registers(rgb_lcd_1602_t *lcd)
{
    if (lcd->rgb_addr == 0x2D) {
        lcd->reg_red = 0x01;
        lcd->reg_green = 0x02;
        lcd->reg_blue = 0x03;
    } else if (lcd->rgb_addr == 0x6B) {
        lcd->reg_red = 0x06;
        lcd->reg_green = 0x05;
        lcd->reg_blue = 0x04;
    } else {
        lcd->reg_red = 0x06;
        lcd->reg_green = 0x07;
        lcd->reg_blue = 0x08;
    }
}

int rgb_lcd_1602_init(rgb_lcd_1602_t *lcd, const struct device *device,
                      uint8_t rgb_addr)
{
    if (!device_is_ready(device)) {
        printk("rgb_lcd: I2C not ready\n");
        return -ENODEV;
    }

    lcd->dev = (struct device *)device;
    lcd->lcd_addr = LCD_ADDRESS;
    lcd->rgb_addr = rgb_addr;
    lcd->control = LCD_DISPLAYON | LCD_CURSOROFF | LCD_BLINKOFF;

    choose_rgb_registers(lcd);

    k_msleep(50);

    //Simple startup sequence for the 16x2 LCD
    for (int i = 0; i < 3; i++) {
        lcd_send_cmd(lcd, LCD_FUNCTIONSET | LCD_4BITMODE | LCD_2LINE | LCD_5x8DOTS);
        k_msleep(5);
    }

    lcd_send_cmd(lcd, LCD_DISPLAYCONTROL | lcd->control);
    k_msleep(2);
    lcd_send_cmd(lcd, LCD_ENTRYMODESET | 0x02);
    k_msleep(2);

    rgb_lcd_1602_clear(lcd);
    rgb_chip_init(lcd);
    return 0;
}

int rgb_lcd_1602_clear(const rgb_lcd_1602_t *lcd)
{
    const uint8_t buf[2] = {LCD_COMMAND, LCD_CLEARDISPLAY};
    int ret = i2c_write(lcd->dev, buf, sizeof(buf), lcd->lcd_addr);
    k_msleep(2);
    return ret;
}

int rgb_lcd_1602_set_cursor(const rgb_lcd_1602_t *lcd, uint8_t col, uint8_t row)
{
    uint8_t addr = (row == 0) ? (0x80 | col) : (0xC0 | col);
    const uint8_t buf[2] = {LCD_COMMAND, addr};
    return i2c_write(lcd->dev, buf, sizeof(buf), lcd->lcd_addr);
}

int rgb_lcd_1602_write_char(const rgb_lcd_1602_t *lcd, uint8_t data)
{
    const uint8_t buf[2] = {LCD_DATA, data};
    return i2c_write(lcd->dev, buf, sizeof(buf), lcd->lcd_addr);
}

int rgb_lcd_1602_set_rgb(const rgb_lcd_1602_t *lcd,
                         uint8_t r, uint8_t g, uint8_t b)
{
    int ret = 0;

    ret |= rgb_reg_write(lcd, lcd->reg_red, r);
    ret |= rgb_reg_write(lcd, lcd->reg_green, g);
    ret |= rgb_reg_write(lcd, lcd->reg_blue, b);

    return ret;
}
