#include "input.h"
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "display.h"
#include "location.h"

static ui_state_t *ui;
static alarm_time_t *alarm;

// Characters we can choose from when writing a city with the buttons
static const char edit_chars[] =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,-";

// Short list of cities so it is easier to test the weather screen
static const char *quick_cities[] = {
    "Kristiansand",
    "Grimstad",
    "Oslo",
    "Bergen",
    "Trondheim",
    "London",
    "Paris"
};

static int quick_city_index;

void input_init(ui_state_t *ui_ptr, alarm_time_t *alarm_ptr)
{
    // Keep pointers to the two states this file needs to change
    ui = ui_ptr;
    alarm = alarm_ptr;
}

static char next_char(char current)
{
    // Go to the next allowed character, and wrap around at the end
    const char *p = strchr(edit_chars, current);

    if (p == NULL || p[1] == '\0') {
        return edit_chars[0];
    }

    return p[1];
}

static char previous_char(char current)
{
    // Same as next_char, but backwards
    const char *p = strchr(edit_chars, current);

    if (p == NULL || p == edit_chars) {
        return edit_chars[strlen(edit_chars) - 1];
    }

    return p[-1];
}

static void flash_color(uint8_t r, uint8_t g, uint8_t b)
{
    // Small color blink so the user sees that a button action worked
    display_set_color(r, g, b);
    k_msleep(200);
    display_set_color(255, 255, 255);
}

static bool is_normal_screen(void)
{
    return ui->screen == SCREEN_CLOCK ||
           ui->screen == SCREEN_TEMP ||
           ui->screen == SCREEN_WEATHER ||
           ui->screen == SCREEN_NEWS;
}

static int city_count(void)
{
    return (int)(sizeof(quick_cities) / sizeof(quick_cities[0]));
}

static void copy_to_location_buffer(const char *text)
{
    // The LCD line is 16 chars, so the city buffer is kept the same size
    memset(ui->loc_buf, ' ', LOC_BUF_LEN);
    ui->loc_buf[LOC_BUF_LEN] = '\0';

    if (text != NULL) {
        size_t len = strlen(text);
        if (len > LOC_BUF_LEN) {
            len = LOC_BUF_LEN;
        }
        memcpy(ui->loc_buf, text, len);
    }
}

static void choose_quick_city(int step)
{
    // UP/DOWN moves through the test cities
    int count = city_count();

    quick_city_index += step;
    if (quick_city_index < 0) {
        quick_city_index = count - 1;
    }
    if (quick_city_index >= count) {
        quick_city_index = 0;
    }

    copy_to_location_buffer(quick_cities[quick_city_index]);
    ui->loc_pos = 0;
    ui->loc_manual = false;
}

static void open_location_editor(void)
{
    // Start with the current city when the location screen opens
    const char *city = location_get_city();

    copy_to_location_buffer(city);
    ui->loc_pos = 0;
    ui->loc_manual = false;
    quick_city_index = 0;

    for (int i = 0; i < city_count(); i++) {
        if (city != NULL && strcmp(city, quick_cities[i]) == 0) {
            quick_city_index = i;
            break;
        }
    }

    ui->screen = SCREEN_SET_LOCATION;
}

static void save_location(void)
{
    // Remove spaces at the end before saving the city
    for (int i = LOC_BUF_LEN - 1; i >= 0; i--) {
        if (ui->loc_buf[i] == ' ') {
            ui->loc_buf[i] = '\0';
        } else {
            break;
        }
    }

    if (ui->loc_buf[0] != '\0') {
        location_set_city(ui->loc_buf);
        printk("City changed to: %s\n", location_get_city());
    } else {
        printk("City not changed\n");
    }

    ui->loc_manual = false;
    ui->screen = SCREEN_CLOCK;
}

static void handle_next_short(void)
{
    // NEXT is used for mute, alarm editing, city editing, or screen change
    if (alarm->state == ALARM_ACTIVE || alarm->state == ALARM_SNOOZED) {
        alarm_mute(alarm);
        return;
    }

    if (ui->screen == SCREEN_SET_ALARM) {
        if (ui->edit == EDIT_HOURS) {
            ui->edit = EDIT_MINUTES;
        } else {
            alarm->enabled = true;
            ui->edit = EDIT_HOURS;
            ui->screen = SCREEN_CLOCK;
        }
        return;
    }

    if (ui->screen == SCREEN_SET_LOCATION) {
        if (ui->loc_manual) {
            ui->loc_buf[ui->loc_pos] = next_char(ui->loc_buf[ui->loc_pos]);
        } else {
            save_location();
            flash_color(0, 255, 255);
        }
        return;
    }

    ui_cycle_info_screen(ui);
}

static void handle_next_long(void)
{
    if (ui->screen == SCREEN_CLOCK && alarm->state == ALARM_IDLE) {
        alarm_toggle_enabled(alarm);
        if (alarm->enabled) {
            flash_color(0, 255, 0);
        } else {
            flash_color(255, 0, 0);
        }
        return;
    }

    if (ui->screen == SCREEN_SET_LOCATION) {
        save_location();
        flash_color(0, 255, 255);
    }
}

static void handle_up_short(void)
{
    if (alarm->state == ALARM_ACTIVE) {
        alarm_snooze(alarm);
        return;
    }

    if (ui->screen == SCREEN_SET_ALARM) {
        if (ui->edit == EDIT_HOURS) {
            alarm_inc_hours(alarm);
        } else {
            alarm_inc_minutes(alarm);
        }
        return;
    }

    if (ui->screen == SCREEN_SET_LOCATION) {
        if (ui->loc_manual) {
            ui->loc_buf[ui->loc_pos] = next_char(ui->loc_buf[ui->loc_pos]);
        } else {
            choose_quick_city(1);
        }
    }
}

static void handle_up_long(void)
{
    // Long UP opens alarm editing, or moves the cursor in manual city mode. //
    if (ui->screen == SCREEN_SET_LOCATION) {
        if (!ui->loc_manual) {
            ui->loc_manual = true;
            flash_color(0, 0, 255);
        } else {
            ui->loc_pos = (ui->loc_pos + 1) % LOC_BUF_LEN;
        }
        return;
    }

    if (alarm->state == ALARM_IDLE && is_normal_screen()) {
        ui->screen = SCREEN_SET_ALARM;
        ui->edit = EDIT_HOURS;
        flash_color(0, 0, 255);
    }
}

static void handle_down_short(void)
{
    if (alarm->state == ALARM_ACTIVE || alarm->state == ALARM_SNOOZED) {
        alarm_mute(alarm);
        return;
    }

    if (ui->screen == SCREEN_SET_ALARM) {
        if (ui->edit == EDIT_HOURS) {
            alarm_dec_hours(alarm);
        } else {
            alarm_dec_minutes(alarm);
        }
        return;
    }

    if (ui->screen == SCREEN_SET_LOCATION) {
        if (ui->loc_manual) {
            ui->loc_buf[ui->loc_pos] = previous_char(ui->loc_buf[ui->loc_pos]);
        } else {
            choose_quick_city(-1);
        }
    }
}

static void handle_down_long(void)
{
    // Long DOWN opens the city screen. If already there, it clears the text. //
    if (alarm->state != ALARM_IDLE) {
        return;
    }

    if (is_normal_screen()) {
        open_location_editor();
        flash_color(255, 255, 0);
        return;
    }

    if (ui->screen == SCREEN_SET_LOCATION) {
        memset(ui->loc_buf, ' ', LOC_BUF_LEN);
        ui->loc_buf[LOC_BUF_LEN] = '\0';
        ui->loc_pos = 0;
        ui->loc_manual = true;
        flash_color(255, 100, 0);
    }
}

static void handle_short_press(button_id_t id)
{
    switch (id) {
    case BTN_NEXT:
        handle_next_short();
        break;
    case BTN_UP:
        handle_up_short();
        break;
    case BTN_DOWN:
        handle_down_short();
        break;
    default:
        break;
    }
}

static void handle_long_press(button_id_t id)
{
    switch (id) {
    case BTN_NEXT:
        handle_next_long();
        break;
    case BTN_UP:
        handle_up_long();
        break;
    case BTN_DOWN:
        handle_down_long();
        break;
    default:
        break;
    }
}

void input_handle_event(const button_event_t *event)
{
    if (event == NULL) {
        return;
    }

    if (event->type == BTN_EVT_SHORT) {
        handle_short_press(event->id);
    } else {
        handle_long_press(event->id);
    }
}
