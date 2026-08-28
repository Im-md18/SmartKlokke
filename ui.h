#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include "alarm.h"
#include "clock_app.h"

#define LOC_BUF_LEN 16  /* Same length as one LCD line. */

/* The first screens are the normal screens we cycle through. */
typedef enum {
    SCREEN_CLOCK = 0,
    SCREEN_TEMP,
    SCREEN_WEATHER,
    SCREEN_NEWS,
    SCREEN_COUNT,
    /* Edit screens use higher values so they are not part of normal cycling. */
    SCREEN_SET_ALARM = 100,
    SCREEN_SET_LOCATION = 101
} screen_t;

typedef enum {
    EDIT_HOURS = 0,
    EDIT_MINUTES
} edit_field_t;

typedef struct {
    /* Small state object for what the user is doing on the LCD. */
    screen_t screen;
    edit_field_t edit;
    char loc_buf[LOC_BUF_LEN + 1];
    int loc_pos;
    bool loc_manual;
} ui_state_t;

struct geo_time_data;

void ui_init(ui_state_t *ui);
void ui_render(const ui_state_t *ui,
               const clock_state_t *clock,
               const alarm_time_t *alarm);
void ui_show_startup(const struct geo_time_data *geo);
void ui_cycle_info_screen(ui_state_t *ui);

#endif
