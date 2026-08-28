#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <string.h>
#include "display.h"
#include "ui.h"
#include "input.h"
#include "buttons.h"
#include "buzzer.h"
#include "sensors.h"
#include "weather.h"
#include "news.h"
#include "location.h"
#include "clock_app.h"
#include "alarm.h"
#include "net_time.h"


#define UI_REFRESH_MS      100
#define SENSOR_REFRESH_MS  2000
#define WEATHER_REFRESH_MS (15 * 60 * 1000)
#define NEWS_REFRESH_MS    (15 * 60 * 1000)
#define NEWS_SCROLL_MS     300
#define WEATHER_RETRY_MS   30000
#define FALLBACK_EPOCH     1713172800
#define FALLBACK_TZ_SEC    3600
#define FALLBACK_DST_SEC   3600

static ui_state_t ui;
static clock_state_t app_clock;
static alarm_time_t app_alarm;

static void update_buzzer(void)
{
    bool alarm_should_sound = app_alarm.enabled && app_alarm.state == ALARM_ACTIVE;

    if (alarm_should_sound && !buzzer_is_active()) {
        buzzer_start();
    }

    if (!alarm_should_sound && buzzer_is_active()) {
        buzzer_stop();
    }
}
static void maybe_refresh_weather(void)
{
    static char last_city[32] = "";
    static int64_t last_success = 0;
    static int64_t last_try = 0;

    if (ui.screen != SCREEN_WEATHER) {
        return;
    }

    const char *city = location_get_city();
    int64_t now = k_uptime_get();

    bool first_fetch = !weather_has_data();
    bool city_changed = strcmp(last_city, city) != 0;
    bool time_to_refresh = (now - last_success) >= WEATHER_REFRESH_MS;

    if (!(first_fetch || city_changed || time_to_refresh)) {
        return;
    }

    // If weather fails, wait a little before trying again
    if (last_try != 0 && now - last_try < WEATHER_RETRY_MS) {
        return;
    }

    printk("Fetching weather for: %s\n", city);
    last_try = now;

    if (weather_fetch() == 0) {
        last_success = now;
        strncpy(last_city, city, sizeof(last_city) - 1);
        last_city[sizeof(last_city) - 1] = '\0';
    }
}

static void maybe_refresh_news(void)
{
    static int64_t last_fetch = 0;

    if (ui.screen != SCREEN_NEWS) {
        return;
    }
    int64_t now = k_uptime_get();
    int64_t wait_time = news_has_data() ? NEWS_REFRESH_MS : 10000;

    if (last_fetch != 0 && now - last_fetch < wait_time) {
        return;
    }

    printk("Fetching news\n");
    last_fetch = now;
    news_fetch();
}

static void setup_time_and_location(void)
{
    geo_time_data_t geo;

    display_print_2("Wi-Fi...", "Connecting");

    if (net_time_wifi_connect() != 0) {
        display_print_2("Wi-Fi failed", "Fallback time");
        k_msleep(2000);
        clock_app_init(&app_clock, FALLBACK_EPOCH, FALLBACK_TZ_SEC, FALLBACK_DST_SEC);
        return;
    }

    display_print_2("Wi-Fi OK", "Fetching API...");
    k_msleep(500);

    if (net_time_fetch_geolocation(&geo) != 0) {
        display_print_2("API failed", "Fallback time");
        k_msleep(1500);
        clock_app_init(&app_clock, FALLBACK_EPOCH, FALLBACK_TZ_SEC, FALLBACK_DST_SEC);
        return;
    }
    // Show the startup information once, as the assignment asks for
    ui_show_startup(&geo);

    clock_app_init(&app_clock, geo.epoch_utc,
                   geo.tz_offset_sec, geo.dst_offset_sec);
    location_set_city(geo.city);
}

static int init_hardware(void)
{
    const struct device *i2c1 = DEVICE_DT_GET(DT_NODELABEL(i2c1));

    if (!device_is_ready(i2c1)) {
        printk("I2C1 not ready\n");
        return -1;
    }

    if (display_init(i2c1) != 0) {
        printk("LCD init failed\n");
        return -1;
    }

    display_set_color(255, 255, 255);
    display_print_2("Smart Clock", "Booting...");
    k_msleep(800);

    if (buttons_init(input_handle_event) != 0) {
        printk("Buttons init failed\n");
        return -1;
    }

    buzzer_init();
    sensors_init();
    return 0;
}

int main(void)
{
    printk("Smart clock starting\n");

    ui_init(&ui);
    alarm_init(&app_alarm, 7, 30, false);
    input_init(&ui, &app_alarm);

    if (init_hardware() != 0) {
        return -1;
    }

    setup_time_and_location();
    display_set_color(255, 255, 255);

    int64_t last_tick = k_uptime_get();
    int64_t last_sensor = last_tick;
    int64_t last_scroll = last_tick;

    while (1) {
        int64_t now = k_uptime_get();

        // Update the clock and alarm once per second
        if (now - last_tick >= 1000) {
            int hour;
            int minute;
            int second;

            clock_app_tick_1s(&app_clock);
            last_tick += 1000;

            clock_app_get_local_hms(&app_clock, &hour, &minute, &second);
            alarm_tick(&app_alarm, hour, minute, second);
        }

        if (now - last_sensor >= SENSOR_REFRESH_MS) {
            sensors_update();
            last_sensor = now;
        }

        // Weather and news are only fetched when their screens are open
        maybe_refresh_weather();
        maybe_refresh_news();

        if (ui.screen == SCREEN_NEWS && now - last_scroll >= NEWS_SCROLL_MS) {
            news_scroll_tick();
            last_scroll = now;
        }

        update_buzzer();
        ui_render(&ui, &app_clock, &app_alarm);

        k_msleep(UI_REFRESH_MS);
    }

    return 0;
}
