#include "ui.h"
#include <string.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include "display.h"
#include "sensors.h"
#include "weather.h"
#include "news.h"
#include "net_time.h"

void ui_init(ui_state_t *ui)
{
    // Start on the normal clock screen
    ui->screen = SCREEN_CLOCK;
    ui->edit = EDIT_HOURS;
    ui->loc_pos = 0;
    ui->loc_manual = false;
    memset(ui->loc_buf, 0, sizeof(ui->loc_buf));
}

void ui_show_startup(const struct geo_time_data *geo)
{
    // Show the required startup information one time after boot
    char l1[17];
    char l2[17];

    snprintf(l1, sizeof(l1), "Unix epoch time:");
    snprintf(l2, sizeof(l2), "%lld", (long long)geo->epoch_utc);
    display_print_2(l1, l2);
    k_msleep(2000);

    snprintf(l1, sizeof(l1), "Lat: %.10s", geo->latitude);
    snprintf(l2, sizeof(l2), "Lon: %.10s", geo->longitude);
    display_print_2(l1, l2);
    k_msleep(2000);

    snprintf(l1, sizeof(l1), "City:");
    snprintf(l2, sizeof(l2), "%.16s", geo->city);
    display_print_2(l1, l2);
    k_msleep(2000);
}

static void render_clock(const clock_state_t *clock, const alarm_time_t *alarm)
{
    // First line is date/time, second line is alarm status
    char l1[17];
    char l2[17];

    clock_app_format_top_line(l1, sizeof(l1), clock);
    alarm_format_line(l2, sizeof(l2), alarm);
    display_print_2(l1, l2);
}

static void render_temp(void)
{
    // Temperature screen also changes the LCD color a little
    char l1[17];
    char l2[17];
    double temp;

    sensors_format_temp_line(l1, sizeof(l1));
    sensors_format_hum_line(l2, sizeof(l2));
    display_print_2(l1, l2);

    if (sensors_get_temp_c(&temp) == 0) {
        if (temp >= 30.0) {
            display_set_color(255, 0, 0);
        } else {
            display_set_color(0, 255, 0);
        }
    }
}

static void render_weather(void)
{
    char l1[17];
    char l2[17];

    weather_format_line1(l1, sizeof(l1));
    weather_format_line2(l2, sizeof(l2));
    display_print_2(l1, l2);
}

static void render_news(void)
{
    char l1[17];
    char l2[17];

    snprintf(l1, sizeof(l1), "%-16s", NEWS_SOURCE);
    news_format_line2(l2, sizeof(l2));
    display_print_2(l1, l2);
}

static void render_set_alarm(const ui_state_t *ui, const alarm_time_t *alarm)
{
    char l1[17];
    char l2[17];

    if (ui->edit == EDIT_HOURS) {
        snprintf(l1, sizeof(l1), "Set Alarm Hour ");
    } else {
        snprintf(l1, sizeof(l1), "Set Alarm Min  ");
    }

    snprintf(l2, sizeof(l2), "    %02d:%02d", alarm->hours, alarm->minutes);
    display_print_2(l1, l2);
}

static void render_set_location(const ui_state_t *ui)
{
    // Show either quick city mode or manual city writing
    char l1[17];
    char l2[17];
    size_t text_len = strlen(ui->loc_buf);

    if (ui->loc_manual) {
        snprintf(l1, sizeof(l1), "Manual city:   ");
    } else {
        snprintf(l1, sizeof(l1), "Choose city:   ");
    }

    for (int i = 0; i < 16; i++) {
        if ((size_t)i < text_len) {
            l2[i] = ui->loc_buf[i];
        } else {
            l2[i] = ' ';
        }
    }
    l2[16] = '\0';

    if (ui->loc_manual && ui->loc_pos < 16) {
        // Blink the cursor so it is easier to see which letter is selected
        bool show_cursor = ((k_uptime_get() / 500) % 2) == 0;
        if (show_cursor) {
            l2[ui->loc_pos] = '_';
        }
    }

    display_print_2(l1, l2);
}

void ui_render(const ui_state_t *ui,
               const clock_state_t *clock,
               const alarm_time_t *alarm)
{
    // Pick the correct screen to draw on the LCD
    switch (ui->screen) {
    case SCREEN_CLOCK:
        render_clock(clock, alarm);
        break;
    case SCREEN_TEMP:
        render_temp();
        break;
    case SCREEN_WEATHER:
        render_weather();
        break;
    case SCREEN_NEWS:
        render_news();
        break;
    case SCREEN_SET_ALARM:
        render_set_alarm(ui, alarm);
        break;
    case SCREEN_SET_LOCATION:
        render_set_location(ui);
        break;
    default:
        render_clock(clock, alarm);
        break;
    }
}

void ui_cycle_info_screen(ui_state_t *ui)
{
    // Short NEXT moves through the normal information screens
    int next = (int)ui->screen + 1;

    if (next >= SCREEN_COUNT) {
        next = SCREEN_CLOCK;
    }

    ui->screen = (screen_t)next;

    if (ui->screen != SCREEN_TEMP) {
        display_set_color(255, 255, 255);
    }
}
