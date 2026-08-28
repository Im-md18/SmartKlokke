#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    // Time is stored as UTC epoch, plus offsets for local display
    int64_t epoch_utc;
    int tz_offset_sec;
    int dst_offset_sec;
} clock_state_t;

void clock_app_init(clock_state_t *clock,
                    int64_t epoch_utc,
                    int tz_offset_sec,
                    int dst_offset_sec);
void clock_app_tick_1s(clock_state_t *clock);
void clock_app_format_top_line(char *buf, size_t len,
                               const clock_state_t *clock);
void clock_app_get_local_hms(const clock_state_t *clock,
                             int *hour, int *minute, int *second);

#endif
