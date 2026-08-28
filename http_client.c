#include "http_client.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/socket.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>

LOG_MODULE_REGISTER(http_client, LOG_LEVEL_INF);

#define RECV_TIMEOUT_MS 15000
#define QUIET_BREAK_MS  1500
#define DNS_RETRIES     8
#define DNS_WAIT_SEC    3

const char *http_find_body(const char *resp)
{
    const char *body = strstr(resp, "\r\n\r\n");
    return body ? body + 4 : resp;
}

// Sjekker om en host-streng er en gyldig IPv4-adresse
// Skiller mellom IP-adresser ("192.168.1.1") og domenenavn ("google.com")
// Bruker Zephyrs innebygde funksjon for å konvertere tekst til binær IP

static bool is_ipv4_literal(const char *host)
{
    struct in_addr addr;
	// zsock_inet_pton konverterer text IP til binært
	// Returnerer 1 hvis konverteringen går gjennom
    return zsock_inet_pton(AF_INET, host, &addr) == 1;
}

// Kobler direkte til en server via IPv4  - visst vi ikke har uten DNS-oppslag,
// Denne funksjonen brukes når vi allerede har en IP-adress og slipper DNS
//  Oppretter en TCP socket og kobler til adresse og port
static int connect_ipv4_literal(const char *host, const char *port)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));

    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)atoi(port));

    if (zsock_inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        LOG_ERR("Invalid IPv4 address: %s", host);
        return -1;
    }
// tcp socket
    int sock = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) {
        LOG_ERR("socket() failed (%d)", errno);
        return -1;
    }
 // koble til servern med konfiguert adresse
    if (zsock_connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        LOG_ERR("connect() failed (%d)", errno);
        zsock_close(sock);
        return -1;
    }

    return sock;
}

//Utfører DNS-oppslag for å oversette domenenavn til IP-adresse
// den prøver flere ganger (ustabil tilkobling)
static int dns_resolve(const char *host, const char *port,
                       struct zsock_addrinfo **res)
{
    struct zsock_addrinfo hints = {
        .ai_family = AF_INET,
        .ai_socktype = SOCK_STREAM,
    };

    int ret = -1;
	// DNS når den ikke er klar på oppstart
    for (int i = 0; i < DNS_RETRIES; i++) {
        ret = zsock_getaddrinfo(host, port, &hints, res);

        if (ret == 0) {
            return 0;
        }

        LOG_WRN("DNS attempt %d/%d failed (%d)",
                i + 1, DNS_RETRIES, ret);

        k_sleep(K_SECONDS(DNS_WAIT_SEC));
    }

    return ret;
}
//hovedfunksjon for server tilkobling velger riktig tilkoblingsmetode automatisk
//Visst host er ip kobler til direkte / domenenavn fører til DNS oppslag først
static int connect_host(const char *host, const char *port)
{
	// ipv4 adresse tilfelle
    if (is_ipv4_literal(host)) {
        LOG_INF("Using direct IPv4 connection to %s:%s", host, port);
        return connect_ipv4_literal(host, port);
    }
//Domenenavn fører til DNS oppslag
    struct zsock_addrinfo *res = NULL;

    if (dns_resolve(host, port, &res) != 0) {
        LOG_ERR("DNS failed for host %s", host);
        return -1;
    }
	// Opprett socket med adresseinformasjon fra DNS
    int sock = zsock_socket(res->ai_family, res->ai_socktype, IPPROTO_TCP);
    if (sock < 0) {
        LOG_ERR("socket() failed (%d)", errno);
        zsock_freeaddrinfo(res);
        return -1;
    }
	// Koble til serveren ved hjelp av DNS-resultatet
    int ret = zsock_connect(sock, res->ai_addr, res->ai_addrlen);
    zsock_freeaddrinfo(res);

    if (ret < 0) {
        LOG_ERR("connect() failed (%d)", errno);
        zsock_close(sock);
        return -1;
    }

    return sock;
}

int http_get(const char *host, const char *port, const char *path,
             const char *user_agent, const char *accept,
             char *recv_buf, size_t buf_size)
{
    LOG_INF("GET http://%s%s", host, path);

    int sock = connect_host(host, port);
    if (sock < 0) {
        return -1; //feil tilkobling
    }

    char req[512]; //buffer for http responsen

    int req_len = snprintf(req, sizeof(req),
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "User-Agent: %s\r\n"
        "Accept: %s\r\n"
        "Connection: close\r\n"
        "\r\n",
        path, host, user_agent, accept);

    if (req_len <= 0 || req_len >= (int)sizeof(req)) {
        LOG_ERR("HTTP request too large");
        zsock_close(sock);
        return -1;
    }

    int sent = zsock_send(sock, req, req_len, 0);
    if (sent < 0) {
        LOG_ERR("send() failed (%d)", errno);
        zsock_close(sock);
        return -1;
    }

    int total = 0;

    // Resons parsed som tekst
    memset(recv_buf, 0, buf_size);

    int64_t deadline = k_uptime_get() + RECV_TIMEOUT_MS;

    while (total < (int)(buf_size - 1)) {
        int64_t remaining = deadline - k_uptime_get();

        if (remaining <= 0) {
            LOG_WRN("Receive timeout");
            break;
        }

        struct zsock_pollfd pfd = {
            .fd = sock,
            .events = ZSOCK_POLLIN
        };

        // Venter kortere for mer data når responsen starter
        int poll_wait = (total > 0) ? QUIET_BREAK_MS : (int)remaining;

        if (poll_wait > (int)remaining) {
            poll_wait = (int)remaining;
        }

        int pr = zsock_poll(&pfd, 1, poll_wait);

        if (pr < 0) {
            LOG_WRN("poll() failed (%d), keeping received data if any", errno);
            break;
        }
// timeout uten data
        if (pr == 0) {
            if (total > 0) {
                break;
            }
            continue;
        }
// leser tilgjengelig data fra socket
        int n = zsock_recv(sock,
                           recv_buf + total,
                           buf_size - total - 1,
                           0);

        if (n < 0) {
            LOG_WRN("recv() failed (%d), keeping received data if any", errno);
            break;
        }

        if (n == 0) {
            break;
        }

        total += n;
        recv_buf[total] = '\0';
    }
	//Lukke socket og sjekke etter bytes
    zsock_close(sock);

    if (total <= 0) {
        LOG_ERR("No data from %s", host);
        return -1;
    }

    return total;
}