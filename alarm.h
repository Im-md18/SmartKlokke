#ifndef ALARM_H
#define ALARM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ALARM_AUTO_MUTE_MS (10 * 60 * 1000)
#define ALARM_SNOOZE_MS    (5 * 60 * 1000)

//The alarm can be idle, ringing, or waiting after snooze
typedef enum {
    ALARM_IDLE = 0,
    ALARM_ACTIVE,
    ALARM_SNOOZED
} alarm_state_t;

typedef struct {
    // Stores both the alarm time and what state the alarm is in now
    int hours;
    int minutes;
    bool enabled;
    alarm_state_t state;
    int64_t active_since_ms;
    int64_t snooze_until_ms;
} alarm_time_t;

void alarm_init(alarm_time_t *alarm, int hours, int minutes, bool enabled);

void alarm_inc_hours(alarm_time_t *alarm);
void alarm_dec_hours(alarm_time_t *alarm);
void alarm_inc_minutes(alarm_time_t *alarm);
void alarm_dec_minutes(alarm_time_t *alarm);

void alarm_format_line(char *buf, size_t len, const alarm_time_t *alarm);
void alarm_mute(alarm_time_t *alarm);
void alarm_snooze(alarm_time_t *alarm);
void alarm_toggle_enabled(alarm_time_t *alarm);
bool alarm_tick(alarm_time_t *alarm, int hour, int minute, int second);

#endif
