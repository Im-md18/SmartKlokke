#ifndef WEATHER_H
#define WEATHER_H

#include <stdbool.h>
#include <stddef.h>

int weather_fetch(void);
bool weather_has_data(void);
void weather_format_line1(char *buf, size_t len);
void weather_format_line2(char *buf, size_t len);

#endif
