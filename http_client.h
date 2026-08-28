#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <stddef.h>

int http_get(const char *host, const char *port, const char *path,
             const char *user_agent, const char *accept,
             char *recv_buf, size_t buf_size);
const char *http_find_body(const char *resp);

#endif
