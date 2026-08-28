#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <zephyr/device.h>

int display_init(const struct device *i2c_dev);
void display_print_2(const char *line1, const char *line2);
void display_set_color(uint8_t r, uint8_t g, uint8_t b);

#endif
