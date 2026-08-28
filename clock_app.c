#include "clock_app.h"
#include <stdio.h>
#include <time.h>

static const char *days[] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
};

static const char *months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

void clock_app_init(clock_state_t *clock,
                    int64_t epoch_utc,
                    int tz_offset_sec,
                    int dst_offset_sec)
{
    // Store the time data we got from the geolocation API
    clock->epoch_utc = epoch_utc;
    clock->tz_offset_sec = tz_offset_sec;
    clock->dst_offset_sec = dst_offset_sec;
}

void clock_app_tick_1s(clock_state_t *clock)
{
    // The main loop calls this every second
    clock->epoch_utc++;
}

static void get_local_time(const clock_state_t *clock, struct tm *out)
{
    // Convert UTC epoch to local time using timezone and DST offset
    time_t local_time = (time_t)(clock->epoch_utc +
                                 clock->tz_offset_sec +
                                 clock->dst_offset_sec);
    gmtime_r(&local_time, out);
}

void clock_app_format_top_line(char *buf, size_t len,
                               const clock_state_t *clock)
{
    // Format the main clock line for the 16x2 display
    struct tm now;

    get_local_time(clock, &now);
    snprintf(buf, len, "%s %02d %s %02d:%02d",
             days[now.tm_wday], now.tm_mday, months[now.tm_mon],
             now.tm_hour, now.tm_min);
}

void clock_app_get_local_hms(const clock_state_t *clock,
                             int *hour, int *minute, int *second)
{
    // Main uses this to compare current time with the alarm time
    struct tm now;

    get_local_time(clock, &now);

    if (hour != NULL) {
        *hour = now.tm_hour;
    }
    if (minute != NULL) {
        *minute = now.tm_min;
    }
    if (second != NULL) {
        *second = now.tm_sec;
    }
}
