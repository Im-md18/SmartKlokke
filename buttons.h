#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>

// The three physical buttons used by the app
typedef enum {
    BTN_NEXT = 0,
    BTN_UP,
    BTN_DOWN,
    BTN_COUNT
} button_id_t;

// We only need to know if the press was short or long
typedef enum {
    BTN_EVT_SHORT = 0,
    BTN_EVT_LONG
} button_event_type_t;

typedef struct {
    button_id_t id;
    button_event_type_t type;
} button_event_t;

typedef void (*button_event_cb_t)(const button_event_t *event);

int buttons_init(button_event_cb_t callback);

#endif
