#ifndef SENSORS_H
#define SENSORS_H

#include <stddef.h>

int sensors_init(void);
int sensors_update(void);

void sensors_format_temp_line(char *buf, size_t len);
void sensors_format_hum_line(char *buf, size_t len);
int sensors_get_temp_c(double *out);

#endif
