#include "sensors.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>
#include <stdio.h>
#include <stdbool.h>

LOG_MODULE_REGISTER(sensors, LOG_LEVEL_INF);

static const struct device *hts221;
// Store the last sensor values so the UI can print them later
static struct sensor_value cached_temp;
static struct sensor_value cached_hum;
static bool have_reading;

int sensors_init(void)
{
    hts221 = DEVICE_DT_GET_ANY(st_hts221);
    if (!hts221 || !device_is_ready(hts221)) {
        LOG_ERR("HTS221 not ready");
        return -1;
    }
    LOG_INF("HTS221 ready (%s)", hts221->name);
    sensors_update();
    return 0;
}

// Read new temperature and humidity values from the HTS221 sensor
int sensors_update(void)
{
    if (!hts221) return -1;

    int ret = sensor_sample_fetch(hts221);
    if (ret < 0) { LOG_WRN("fetch failed (%d)", ret); return ret; }

    ret = sensor_channel_get(hts221, SENSOR_CHAN_AMBIENT_TEMP, &cached_temp);
    if (ret < 0) return ret;
    ret = sensor_channel_get(hts221, SENSOR_CHAN_HUMIDITY, &cached_hum);
    if (ret < 0) return ret;

    have_reading = true;
    return 0;
}

// Format temperature so it fits on one LCD line
void sensors_format_temp_line(char *buf, size_t len)
{
    if (!have_reading) { snprintf(buf, len, "Temp: --.- C"); return; }

    int dec   = (cached_temp.val2 + 50000) / 100000;
    int whole = cached_temp.val1;
    if (dec >= 10) { whole += 1; dec -= 10; }
    snprintf(buf, len, "Temp: %d.%d C", whole, dec);
}

// Format humidity so it fits on one LCD line
void sensors_format_hum_line(char *buf, size_t len)
{
    if (!have_reading) { snprintf(buf, len, "Humidity: --%%"); return; }

    int rounded = cached_hum.val1;
    if (cached_hum.val2 >= 500000) rounded++;
    snprintf(buf, len, "Humidity: %d%%", rounded);
}

// Used by the UI to change display color based on room temperature
int sensors_get_temp_c(double *out)
{
    if (!have_reading || !out) return -1;
    *out = (double)cached_temp.val1 + (double)cached_temp.val2 / 1000000.0;
    return 0;
}
