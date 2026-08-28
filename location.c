#include "location.h"
#include <string.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(location, LOG_LEVEL_INF);

#define CITY_MAX 32

// One shared city value used by the weather screen
static char current_city[CITY_MAX];

void location_set_city(const char *city)
{
    // Copy the city name safely so it can be used later
    if (city == NULL) {
        return;
    }

    strncpy(current_city, city, CITY_MAX - 1);
    current_city[CITY_MAX - 1] = '\0';
    LOG_INF("City set: %s", current_city);
}

const char *location_get_city(void)
{
    return current_city;
}
