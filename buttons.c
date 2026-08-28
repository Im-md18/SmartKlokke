#include "buttons.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include <stdbool.h>

#define LONG_PRESS_MS 1000
#define MSGQ_LEN      10

static const struct gpio_dt_spec buttons[BTN_COUNT] = {
    [BTN_NEXT] = GPIO_DT_SPEC_GET(DT_PATH(gpio_keys, button_0), gpios),
    [BTN_UP]   = GPIO_DT_SPEC_GET(DT_PATH(gpio_keys, button_1), gpios),
    [BTN_DOWN] = GPIO_DT_SPEC_GET(DT_PATH(gpio_keys, button_2), gpios),
};

// Button interrupts put events here, and the app reads them later
K_MSGQ_DEFINE(button_msgq, sizeof(button_event_t), MSGQ_LEN, 4);

static struct gpio_callback callbacks[BTN_COUNT];
static int64_t press_start[BTN_COUNT];
static bool pressed[BTN_COUNT];
static button_event_cb_t app_callback;

static void send_event(button_id_t id, button_event_type_t type)
{
    button_event_t event = {
        .id = id,
        .type = type
    };

    k_msgq_put(&button_msgq, &event, K_NO_WAIT);
}

// Called when a button changes between pressed and released
static void handle_edge(button_id_t id)
{
    int value = gpio_pin_get_dt(&buttons[id]);
    if (value < 0) {
        return;
    }

    if (value == 0) {
        // Remember when the press started, so we can check short/long press
        pressed[id] = true;
        press_start[id] = k_uptime_get();
        return;
    }

    if (!pressed[id]) {
        return;
    }

    pressed[id] = false;

    int64_t held_ms = k_uptime_get() - press_start[id];
    if (held_ms >= LONG_PRESS_MS) {
        send_event(id, BTN_EVT_LONG);
    } else {
        send_event(id, BTN_EVT_SHORT);
    }
}

static void next_isr(const struct device *port,
                     struct gpio_callback *cb,
                     gpio_port_pins_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    handle_edge(BTN_NEXT);
}

static void up_isr(const struct device *port,
                   struct gpio_callback *cb,
                   gpio_port_pins_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    handle_edge(BTN_UP);
}

static void down_isr(const struct device *port,
                     struct gpio_callback *cb,
                     gpio_port_pins_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    handle_edge(BTN_DOWN);
}

static gpio_callback_handler_t isr_for_button(button_id_t id)
{
    switch (id) {
    case BTN_NEXT:
        return next_isr;
    case BTN_UP:
        return up_isr;
    case BTN_DOWN:
        return down_isr;
    default:
        return NULL;
    }
}

#define BUTTON_THREAD_STACK 1024
#define BUTTON_THREAD_PRIO  6

K_THREAD_STACK_DEFINE(button_thread_stack, BUTTON_THREAD_STACK);
static struct k_thread button_thread_data;

// This thread sends button events to the main app outside the interrupt
static void button_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);

    button_event_t event;

    while (1) {
        k_msgq_get(&button_msgq, &event, K_FOREVER);
        if (app_callback != NULL) {
            app_callback(&event);
        }
    }
}

int buttons_init(button_event_cb_t callback)
{
    app_callback = callback;

    // Set up all three buttons the same way
    for (int i = 0; i < BTN_COUNT; i++) {
        if (!device_is_ready(buttons[i].port)) {
            printk("buttons: GPIO not ready\n");
            return -ENODEV;
        }

        int ret = gpio_pin_configure_dt(&buttons[i], GPIO_INPUT | GPIO_PULL_UP);
        if (ret != 0) {
            printk("buttons: configure failed (%d)\n", ret);
            return ret;
        }

        ret = gpio_pin_interrupt_configure_dt(&buttons[i], GPIO_INT_EDGE_BOTH);
        if (ret != 0) {
            printk("buttons: interrupt failed (%d)\n", ret);
            return ret;
        }

        gpio_init_callback(&callbacks[i], isr_for_button((button_id_t)i),
                           BIT(buttons[i].pin));
        gpio_add_callback(buttons[i].port, &callbacks[i]);

        pressed[i] = false;
        press_start[i] = 0;
    }

    k_thread_create(&button_thread_data,
                    button_thread_stack,
                    K_THREAD_STACK_SIZEOF(button_thread_stack),
                    button_thread,
                    NULL, NULL, NULL,
                    BUTTON_THREAD_PRIO,
                    0,
                    K_NO_WAIT);
    k_thread_name_set(&button_thread_data, "buttons");

    printk("buttons: ready\n");
    return 0;
}
