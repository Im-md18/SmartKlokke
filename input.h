#ifndef INPUT_H
#define INPUT_H

#include "buttons.h"
#include "ui.h"
#include "alarm.h"

void input_init(ui_state_t *ui, alarm_time_t *alarm);
void input_handle_event(const button_event_t *event);

#endif
