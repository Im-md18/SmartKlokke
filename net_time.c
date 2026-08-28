#include "net_time.h"
#include "http_client.h"
#include "wifi_config.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <errno.h>

LOG_MODULE_REGISTER(net_time, LOG_LEVEL_INF); //logg for modul

#define RECV_BUF_SIZE 2048  // HTTP buffer størrelse
#define WIFI_TRIES    3 // Max wifi forsøk

// semafor for sync av wifi - brettet venter til vi får IP k_give() og k_take() brukes
static K_SEM_DEFINE(got_ip_sem, 0, 1);

static void wifi_event_handler(uint64_t event, struct net_if *iface,
                               void *info, size_t info_len, void *user_data)
{
	// Parametre til Zephyr Api
    ARG_UNUSED(iface);
    ARG_UNUSED(info_len);
    ARG_UNUSED(user_data);

    if (event == NET_EVENT_WIFI_CONNECT_RESULT) {
        const struct wifi_status *status = info;
        if (status->status == 0) {
            LOG_INF("Wi-Fi connected");
        } else {
            LOG_ERR("Wi-Fi failed (%d)", status->status);
        }
    }
// Vi har fått IP
    if (event == NET_EVENT_IPV4_ADDR_ADD) {
        LOG_INF("IPv4 address ready");
        k_sem_give(&got_ip_sem);
    }
}
// Registrer event handler -
//Tar wifi-connection og disconnect hendelser

NET_MGMT_REGISTER_EVENT_HANDLER(wifi_events,
    NET_EVENT_WIFI_CONNECT_RESULT | NET_EVENT_WIFI_DISCONNECT_RESULT,
    wifi_event_handler, NULL);

NET_MGMT_REGISTER_EVENT_HANDLER(ipv4_events,
    NET_EVENT_IPV4_ADDR_ADD,
    wifi_event_handler, NULL);

int net_time_wifi_connect(void)
{
    struct net_if *iface;

    k_sleep(K_SECONDS(5)); //venter 5 sekunder får å vente på netstacken laster inn.
    iface = net_if_get_default(); // standard grensesnitt wifi pointer
    if (iface == NULL) {
        return -ENETDOWN; // ingen nettverksenhet
    }
// tilkoblingsparamtere for wifi_config h fil.
    static struct wifi_connect_req_params params = {
        .ssid        = WIFI_SSID,
        .ssid_length = sizeof(WIFI_SSID) - 1,
        .psk         = WIFI_PASSWORD,
        .psk_length  = sizeof(WIFI_PASSWORD) - 1,
        .channel     = WIFI_CHANNEL_ANY,
        .security    = WIFI_SECURITY_TYPE_PSK,
        .band        = WIFI_FREQ_BAND_2_4_GHZ,
    };
	// Prøv tilkobling opptil WIFI_TRIES ganger
    for (int i = 1; i <= WIFI_TRIES; i++) {
        LOG_INF("Connecting to %s (%d/%d)", WIFI_SSID, i, WIFI_TRIES);
        k_sem_reset(&got_ip_sem);

        int ret = net_mgmt(NET_REQUEST_WIFI_CONNECT, iface,
                           &params, sizeof(params));
        if (ret != 0) {
            LOG_WRN("Wi-Fi request failed (%d)", ret);
            k_sleep(K_SECONDS(3));
            continue;
        }
    	// venter på wifi før api
        if (k_sem_take(&got_ip_sem, K_SECONDS(25)) == 0) {
        	// Fikk IP-adresse! Vent 5 sekunder ekstra for DNS og DHC
            k_sleep(K_SECONDS(5));
            return 0;
        }
 // timeout - prøve på nytt
        net_mgmt(NET_REQUEST_WIFI_DISCONNECT, iface, NULL, 0);
        k_sleep(K_SECONDS(3)); // 3 sekund ventetid før neste forsøk.
    }

    return -ETIMEDOUT; // alle forsøk feilet
}

//hjelpefunksjon finner verdi til json nøkler.
static const char *find_json_value(const char *json, const char *key)
{
    char pattern[48];

    snprintf(pattern, sizeof(pattern), "\"%s\"", key);

    const char *p = strstr(json, pattern); //finne nøkkel i json streng
    if (p == NULL) {
        return NULL;
    }

    p = strchr(p + strlen(pattern), ':'); //hopper til kolon
    if (p == NULL) {
        return NULL;
    }

    p++;
    while (*p == ' ' || *p == '\t') {
        p++;
    }

    return p;
}

static int json_get_string(const char *json, const char *key,
                           char *out, size_t out_size)
{
    const char *p = find_json_value(json, key); // Finn verdien
    size_t i = 0;
	// sjekk om vi har funnet streng
    if (p == NULL || *p != '"') {
        return -1;
    }

    p++;
    while (*p != '\0' && *p != '"' && i < out_size - 1) {
        out[i++] = *p++;
    }

    out[i] = '\0';
    return 0;
}

static int json_get_number(const char *json, const char *key, double *out)
{
    const char *p = find_json_value(json, key);
    char *end;

    if (p == NULL) {
        return -1;
    }

    *out = strtod(p, &end);
    if (end == p) {
        return -1;
    }

    return 0;
}

static bool is_leap_year(int year)
{
    if (year % 400 == 0) {
        return true;
    }
    if (year % 100 == 0) {
        return false;
    }
    return (year % 4 == 0);
}

static int days_in_month(int year, int month)
{
	// Standard dager per måned (0-basert: 0=jan, 1=feb, ...)
    static const int days[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };
// skudd år februar case
    if (month == 1 && is_leap_year(year)) {
        return 29;
    }

    return days[month];
}

static int month_number(const char *name)
{
    static const char *months[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    for (int i = 0; i < 12; i++) {
        if (strncmp(name, months[i], 3) == 0) {
            return i;
        }
    }

    return -1;
}

static int64_t make_epoch_utc(int year, int month, int day,
                              int hour, int minute, int second)
{
    int64_t days = 0;

    for (int y = 1970; y < year; y++) {
        days += is_leap_year(y) ? 366 : 365;
    }

    for (int m = 0; m < month; m++) {
        days += days_in_month(year, m);
    }

    days += day - 1;

    return days * 86400 + hour * 3600 + minute * 60 + second;
}

static int parse_http_date(const char *response, int64_t *epoch_out)
{
    const char *p = strstr(response, "Date: ");
    int day, year, hour, minute, second;
    char month_text[4] = {0};

    if (p == NULL) {
        p = strstr(response, "date: ");
    }
    if (p == NULL) {
        return -1;
    }

    p = strchr(p, ',');
    if (p == NULL) {
        return -1;
    }
    p++;

    while (*p == ' ') {
        p++;
    }
	// Parser: "15 Nov 1991 08:12:31"
	// %d = dag, %3s = 3-bokstavers måned, %d = år
	// %d:%d:%d = time:minutt:sekund
    if (sscanf(p, "%d %3s %d %d:%d:%d",
               &day, month_text, &year, &hour, &minute, &second) != 6) {
        return -1;
    }

    int month = month_number(month_text);
    if (month < 0) {
        return -1;
    }
// beregne unix epoch tid
    *epoch_out = make_epoch_utc(year, month, day, hour, minute, second);
    return 0;
}

int net_time_fetch_geolocation(geo_time_data_t *out)
{
    static char recv_buf[RECV_BUF_SIZE];

    if (out == NULL) {
        return -1;
    }
    memset(out, 0, sizeof(*out));
	// Hent geolokasjonsdata fra ip-api.com
	// // Forespør spesifikke felt for å minimere datamengden
	int n = http_get("ip-api.com", "80",
                     "/json/?fields=status,country,city,lat,lon,timezone,offset",
                     "ZephyrClock/1.0",
                     "application/json",
                     recv_buf, sizeof(recv_buf));
    if (n < 0) {
        return -1;
    }
// tid uavhengig av lokasjon hentes fra HTTP date header
    if (parse_http_date(recv_buf, &out->epoch_utc) != 0) {
        LOG_ERR("Could not read time from HTTP Date header");
        return -1;
    }

    const char *body = http_find_body(recv_buf);
// api status
    char status[16] = {0};
    if (json_get_string(body, "status", status, sizeof(status)) == 0 &&
        strcmp(status, "success") != 0) {
        LOG_ERR("ip-api status: %s", status);
        return -1;
    }

    if (json_get_string(body, "city", out->city, sizeof(out->city)) != 0) {
        strcpy(out->city, "Unknown");
    }
    if (json_get_string(body, "timezone", out->timezone,
                        sizeof(out->timezone)) != 0) {
        strcpy(out->timezone, "UTC");
    }

    double lat = 0.0;
    double lon = 0.0;
    double offset = 0.0;

    json_get_number(body, "lat", &lat);
    json_get_number(body, "lon", &lon);
    json_get_number(body, "offset", &offset);
//kordinater
    snprintf(out->latitude, sizeof(out->latitude), "%.4f", lat);
    snprintf(out->longitude, sizeof(out->longitude), "%.4f", lon);
//tidsone info
    out->tz_offset_sec = (int)offset;
    out->dst_offset_sec = 0;

    LOG_INF("Location: %s, %s", out->city, out->timezone);
    return 0;
}
