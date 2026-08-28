#include "alarm.h"
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

static void alarm_start(alarm_time_t *alarm)
{
    // Used both for normal alarm start and after snooze
    alarm->state = ALARM_ACTIVE;
    alarm->active_since_ms = k_uptime_get();
    alarm->snooze_until_ms = 0;
    printk("Alarm active\n");
}

void alarm_init(alarm_time_t *alarm, int hours, int minutes, bool enabled)
{
    // Set the first alarm time and clear old alarm state
    alarm->hours = hours % 24;
    alarm->minutes = minutes % 60;
    alarm->enabled = enabled;
    alarm->state = ALARM_IDLE;
    alarm->active_since_ms = 0;
    alarm->snooze_until_ms = 0;
}

void alarm_inc_hours(alarm_time_t *alarm)
{
    alarm->hours = (alarm->hours + 1) % 24;
}

void alarm_dec_hours(alarm_time_t *alarm)
{
    alarm->hours = (alarm->hours + 23) % 24;
}

void alarm_inc_minutes(alarm_time_t *alarm)
{
    alarm->minutes = (alarm->minutes + 1) % 60;
}

void alarm_dec_minutes(alarm_time_t *alarm)
{
    alarm->minutes = (alarm->minutes + 59) % 60;
}

void alarm_format_line(char *buf, size_t len, const alarm_time_t *alarm)
{
    // This line is shown at the bottom of the clock screen
    if (!alarm->enabled) {
        snprintf(buf, len, "                ");
        return;
    }

    if (alarm->state == ALARM_ACTIVE) {
        snprintf(buf, len, "Alarm (A)  %02d:%02d", alarm->hours, alarm->minutes);
    } else if (alarm->state == ALARM_SNOOZED) {
        snprintf(buf, len, "Alarm (S)  %02d:%02d", alarm->hours, alarm->minutes);
    } else {
        snprintf(buf, len, "Alarm      %02d:%02d", alarm->hours, alarm->minutes);
    }
}

void alarm_mute(alarm_time_t *alarm)
{
    alarm->state = ALARM_IDLE;
    alarm->active_since_ms = 0;
    alarm->snooze_until_ms = 0;
    printk("Alarm muted\n");
}

void alarm_snooze(alarm_time_t *alarm)
{
    // Snooze pauses the alarm now and starts it again after 5 minutes
    if (alarm->state != ALARM_ACTIVE) {
        return;
    }

    alarm->state = ALARM_SNOOZED;
    alarm->snooze_until_ms = k_uptime_get() + ALARM_SNOOZE_MS;
    alarm->active_since_ms = 0;
    printk("Alarm snoozed\n");
}

void alarm_toggle_enabled(alarm_time_t *alarm)
{
    // Enable or disable the recurring alarm
    alarm->enabled = !alarm->enabled;
    alarm->state = ALARM_IDLE;
    alarm->active_since_ms = 0;
    alarm->snooze_until_ms = 0;
    printk("Alarm %s\n", alarm->enabled ? "enabled" : "disabled");
}

bool alarm_tick(alarm_time_t *alarm, int hour, int minute, int second)
{
    // Called once per second from main to check the alarm
    if (!alarm->enabled) {
        return false;
    }

    int64_t now = k_uptime_get();
    bool started_now = false;

    if (alarm->state == ALARM_IDLE) {
        // Only start at second 0, so it does not start many times in one minute
        if (hour == alarm->hours && minute == alarm->minutes && second == 0) {
            alarm_start(alarm);
            started_now = true;
        }
    } else if (alarm->state == ALARM_ACTIVE) {
        // Stop automatically so the buzzer is not on forever
        if (now - alarm->active_since_ms >= ALARM_AUTO_MUTE_MS) {
            alarm_mute(alarm);
        }
    } else if (alarm->state == ALARM_SNOOZED) {
        if (now >= alarm->snooze_until_ms) {
            alarm_start(alarm);
            started_now = true;
        }
    }

    return started_now;
}
