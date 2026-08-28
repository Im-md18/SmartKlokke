#ifndef BUZZER_H
#define BUZZER_H

#include <stdbool.h>

int buzzer_init(void);
void buzzer_start(void);
void buzzer_stop(void);
bool buzzer_is_active(void);

#endif
