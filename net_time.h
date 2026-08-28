#ifndef NET_TIME_H
#define NET_TIME_H

#include <stdint.h>

typedef struct geo_time_data {
    int64_t epoch_utc;
    int tz_offset_sec;
    int dst_offset_sec;
    char latitude[20];
    char longitude[20];
    char city[32];
    char timezone[40];
} geo_time_data_t;

int net_time_wifi_connect(void);
int net_time_fetch_geolocation(geo_time_data_t *out_data);

#endif
