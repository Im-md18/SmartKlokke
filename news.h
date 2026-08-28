#ifndef NEWS_H
#define NEWS_H

#include <stdbool.h>
#include <stddef.h>

#define NEWS_SOURCE "NRK"

int news_fetch(void);
bool news_has_data(void);
void news_scroll_tick(void);
void news_format_line2(char *buf, size_t len);

#endif
