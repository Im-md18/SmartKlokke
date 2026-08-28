#include "buzzer.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <stdatomic.h>

#define BUZZER_PORT DT_NODELABEL(gpioc)
#define BUZZER_PIN  5

#define HALF_PERIOD_US 250
#define BEEP_ON_MS     200
#define BEEP_OFF_MS    200

static const struct device *buzzer_dev;
// Shared flag used by the app to start and stop the buzzer thread
static atomic_bool buzzer_on = false;

// Makes a simple beep pattern while buzzer_on is true
static void buzzer_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);

    while (1) {
        if (!atomic_load(&buzzer_on)) {
            gpio_pin_set(buzzer_dev, BUZZER_PIN, 0);
            k_msleep(20);
            continue;
        }

        int64_t tone_end = k_uptime_get() + BEEP_ON_MS;
        while (atomic_load(&buzzer_on) && k_uptime_get() < tone_end) {
            // Toggle the pin quickly to make sound on the piezo
            gpio_pin_set(buzzer_dev, BUZZER_PIN, 1);
            k_busy_wait(HALF_PERIOD_US);
            gpio_pin_set(buzzer_dev, BUZZER_PIN, 0);
            k_busy_wait(HALF_PERIOD_US);
        }

        int64_t pause_end = k_uptime_get() + BEEP_OFF_MS;
        while (atomic_load(&buzzer_on) && k_uptime_get() < pause_end) {
            gpio_pin_set(buzzer_dev, BUZZER_PIN, 0);
            k_msleep(20);
        }
    }
}

#define BUZZER_STACK 1024
#define BUZZER_PRIO  5

K_THREAD_STACK_DEFINE(buzzer_stack, BUZZER_STACK);
static struct k_thread buzzer_tid;

int buzzer_init(void)
{
    buzzer_dev = DEVICE_DT_GET(BUZZER_PORT);
    if (!device_is_ready(buzzer_dev)) {
        printk("buzzer: port not ready\n");
        return -1;
    }

    int ret = gpio_pin_configure(buzzer_dev, BUZZER_PIN, GPIO_OUTPUT_INACTIVE);
    if (ret != 0) {
        printk("buzzer: configure failed (%d)\n", ret);
        return ret;
    }

    k_thread_create(&buzzer_tid, buzzer_stack,
                    K_THREAD_STACK_SIZEOF(buzzer_stack),
                    buzzer_thread, NULL, NULL, NULL,
                    BUZZER_PRIO, 0, K_NO_WAIT);
    k_thread_name_set(&buzzer_tid, "buzzer");

    printk("buzzer: ready\n");
    return 0;
}

void buzzer_start(void)
{
    atomic_store(&buzzer_on, true);
}

void buzzer_stop(void)
{
    atomic_store(&buzzer_on, false);
    if (buzzer_dev != NULL) {
        gpio_pin_set(buzzer_dev, BUZZER_PIN, 0);
    }
}

bool buzzer_is_active(void)
{
    return atomic_load(&buzzer_on);
}
