#include "weather.h"
#include "http_client.h"
#include "location.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

LOG_MODULE_REGISTER(weather, LOG_LEVEL_INF);

#define RECV_BUF_SIZE 1024

static char cached_desc[32];  //lagring for værinformasjon
static char cached_temp[16];
static bool have_data;

// tar api respons Hopper over whitespace i starten
//Finner + eller - tegnet som indikerer temperatur
//Splitter teksten i beskrivelse og temperatur deretter lagrer i værinfo
static void parse_response(const char *body)
{
    while (*body == ' ' || *body == '\r' || *body == '\n') body++;

    const char *line_end = strpbrk(body, "\r\n");
    if (!line_end) line_end = body + strlen(body);

    const char *sign = NULL;
    for (const char *p = body; p < line_end; p++) {
        if ((*p == '+' || *p == '-') &&
            p + 1 < line_end &&
            isdigit((unsigned char)p[1])) {
            sign = p;
        }
    }

    if (!sign) {
        size_t n = line_end - body;
        if (n >= sizeof(cached_desc)) n = sizeof(cached_desc) - 1;
        memcpy(cached_desc, body, n);
        cached_desc[n] = '\0';
        strcpy(cached_temp, "--");
        return;
    }

    const char *desc_end = sign;
    while (desc_end > body && desc_end[-1] == ' ') desc_end--;

    size_t dlen = desc_end - body;
    if (dlen >= sizeof(cached_desc)) dlen = sizeof(cached_desc) - 1;
    memcpy(cached_desc, body, dlen);
    cached_desc[dlen] = '\0';

    char tmp[16] = {0};
    size_t ti = 0;
    if (*sign == '-') tmp[ti++] = '-';
    for (const char *q = sign + 1;
         q < line_end && isdigit((unsigned char)*q) && ti < sizeof(tmp) - 1;
         q++) {
        tmp[ti++] = *q;
    }
    tmp[ti] = '\0';
    if (ti == 0) strcpy(tmp, "--");
    strncpy(cached_temp, tmp, sizeof(cached_temp) - 1);

    LOG_INF("Parsed: '%s' %s", cached_desc, cached_temp);
}


static bool is_coords(const char *loc)
{
    bool has_comma = false;
    bool has_digit = false;
    for (const char *p = loc; *p; p++) {
        if (*p == ',') has_comma = true;
        if (isdigit((unsigned char)*p)) has_digit = true;
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) return false;
    }
    return has_comma && has_digit;
}



// Henter værdata fra wttr.in for nåværende lokasjon
// Bygger URL basert på bynavn eller koordinater, gjør HTTP GET og parser respons
int weather_fetch(void)
{
    const char *city = location_get_city();
    if (!city || city[0] == '\0') {
        LOG_ERR("No city set");
        return -1;
    }

    char path[128];

	// Bygg URL destinasjon: koder mellomrom til + for bynavn
    if (is_coords(city)) {

        snprintf(path, sizeof(path), "/%s?format=%%C+%%t", city);
    } else {
        char encoded_city[64] = {0};
        size_t j = 0;
        for (size_t i = 0; city[i] && j < sizeof(encoded_city) - 1; i++) {
            encoded_city[j++] = (city[i] == ' ') ? '+' : city[i];
        }
        encoded_city[j] = '\0';
        snprintf(path, sizeof(path), "/%s?format=%%C+%%t", encoded_city);
    }

    static char recv_buf[RECV_BUF_SIZE];

    // wttr.in
    int n = http_get("wttr.in", "80", path,
                     "curl/7.88.1", "text/plain",
                     recv_buf, sizeof(recv_buf));
    if (n < 0) return -1;

    parse_response(http_find_body(recv_buf));
    have_data = true;
    return 0;
}

bool weather_has_data(void) { return have_data; }


// formateringer værbeskrivelser og temp + "degrees"
void weather_format_line1(char *buf, size_t len)
{
    if (!have_data) { snprintf(buf, len, "Loading..."); return; }
    snprintf(buf, len, "%.16s", cached_desc);
}

void weather_format_line2(char *buf, size_t len)
{
    if (!have_data) { snprintf(buf, len, "              "); return; }
    snprintf(buf, len, "%s degrees", cached_temp);
}