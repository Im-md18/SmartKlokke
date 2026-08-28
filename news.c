#include "news.h"
#include "http_client.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdio.h>

LOG_MODULE_REGISTER(news, LOG_LEVEL_INF);

#define RECV_BUF_SIZE 12288
#define NUM_HEADLINES 3
#define HEADLINE_MAX  96
#define SEPARATOR     "   ***   "

#define SEP_LEN        (sizeof(SEPARATOR) - 1)
#define SCROLL_BUF_MAX (NUM_HEADLINES * HEADLINE_MAX + NUM_HEADLINES * SEP_LEN + 32)
// Nyhetsoverskriftene lagring
static char headlines[NUM_HEADLINES][HEADLINE_MAX];
static int num_headlines;
static bool have_data;

// Scroll buffer eller for rullende tekst skjerm
static char scroll_buf[SCROLL_BUF_MAX]; // bufferet
static int scroll_len;
static int scroll_pos;

//replace_txt og decode_ent tar html entiteter og rydder rss tekst for eksempel: &amp; blir til  &  (slik at lcd kan lese)
static void replace_text(char *text, const char *from, char to)
{
    char *p = strstr(text, from);
    size_t from_len = strlen(from);

    while (p != NULL) {
        *p = to; // replacement tegnet
        memmove(p + 1, p + from_len, strlen(p + from_len) + 1);
        p = strstr(text, from); // finner neste sted
    }
}

static void decode_entities(char *text)
{
    replace_text(text, "&amp;", '&');
    replace_text(text, "&lt;", '<');
    replace_text(text, "&gt;", '>');
    replace_text(text, "&quot;", '"');
    replace_text(text, "&apos;", '\'');
    replace_text(text, "&#39;", '\'');
    replace_text(text, "&nbsp;", ' ');
}

static void make_lcd_text(char *text)
{
    char *read = text;
    char *write = text;
    bool last_space = false;

    while (*read != '\0') {
        unsigned char c = (unsigned char)*read++;
    	// alle tegn som ikke er ASCII blir mellomrom.
        if (c < 0x20 || c > 0x7E) {
            c = ' ';
        }

        if (c == ' ') {
            if (!last_space && write != text) {
                *write++ = ' ';
                last_space = true;
            }
        } else {
            *write++ = (char)c;
            last_space = false;
        }
    }
	// Fjern mellomrom på slutten av teksten
    while (write > text && write[-1] == ' ') {
        write--;
    }
    *write = '\0';
}

static int copy_title(const char *start, const char *end)
{
    size_t len = end - start;
    if (len >= HEADLINE_MAX) {
        len = HEADLINE_MAX - 1;
    }

    memcpy(headlines[num_headlines], start, len);
    headlines[num_headlines][len] = '\0';

    decode_entities(headlines[num_headlines]);
    make_lcd_text(headlines[num_headlines]);

    if (headlines[num_headlines][0] == '\0') {
        return -1;
    }

    LOG_INF("Headline %d: %s", num_headlines + 1, headlines[num_headlines]);
    num_headlines++;
    return 0;
}

//henter ut Rss overskrift fra rss feed

static int extract_headlines(const char *body)
{
    const char *p = body;
    num_headlines = 0;
//henter opp til nummeret av headlines NUM_HEADLINES
    while (num_headlines < NUM_HEADLINES) {
        const char *item_start = strstr(p, "<item>");
        if (item_start == NULL) {
            item_start = strstr(p, "<item ");
        }
        if (item_start == NULL) {
            break;
        }
        const char *item_end = strstr(item_start, "</item>");  //tom
        if (item_end == NULL) {
            break;
        }

        const char *title_start = strstr(item_start, "<title>");
        if (title_start == NULL || title_start > item_end) {
            p = item_end + 7;
            continue;
        }
        title_start += 7;
// for character data med spesielle tegn
        if (strncmp(title_start, "<![CDATA[", 9) == 0) {
            title_start += 9;
        }

        const char *title_end = strstr(title_start, "</title>");
        if (title_end == NULL || title_end > item_end) {
            p = item_end + 7;
            continue;
        }

        if (title_end - title_start >= 3 &&
            strncmp(title_end - 3, "]]>", 3) == 0) {
            title_end -= 3;
        }

        copy_title(title_start, title_end);
        p = item_end + 7;
    }

    return num_headlines;
}
// for rullende tekst
static void build_scroll_buffer(void)
{
    int pos = 0;

    for (int i = 0; i < 16 && pos < (int)sizeof(scroll_buf) - 1; i++) {
        scroll_buf[pos++] = ' ';
    }

    for (int i = 0; i < num_headlines; i++) {
        int len = strlen(headlines[i]);
        if (pos + len + (int)SEP_LEN >= (int)sizeof(scroll_buf) - 1) {
            break;
        }

        memcpy(scroll_buf + pos, headlines[i], len);
        pos += len;
        memcpy(scroll_buf + pos, SEPARATOR, SEP_LEN);
        pos += SEP_LEN;
    }

    scroll_buf[pos] = '\0';
    scroll_len = pos;
    scroll_pos = 0;
}

int news_fetch(void)
{
    static char recv_buf[RECV_BUF_SIZE];

    int n = http_get("10.229.17.68", "80", "/nrk.php",
                     "ZephyrClock/1.0",
                     "application/rss+xml, text/xml, */*",
                     recv_buf, sizeof(recv_buf));
    if (n < 0) {
        LOG_ERR("news fetch failed");
        return -1;
    }

    const char *body = http_find_body(recv_buf);
    if (extract_headlines(body) == 0) {
        LOG_ERR("No headlines found");
        return -1;
    }

    build_scroll_buffer();
    have_data = true;
    return 0;
}

bool news_has_data(void)
{
    return have_data;
}

void news_scroll_tick(void)
{
    if (scroll_len <= 0) {
        return; // ingen data for scroll eller rullen
    }

    scroll_pos++; // loop når vi er rundt
    if (scroll_pos >= scroll_len) {
        scroll_pos = 0;
    }
}

// Viser loading om vi ikke har data
// Kopier 16 tegn fra rulle buffer
void news_format_line2(char *buf, size_t len)
{
    if (len < 17) {
        return;
    }

    if (!have_data || scroll_len == 0) {
        snprintf(buf, len, "Loading news... ");
        return;
    }

    for (int i = 0; i < 16; i++) {
        buf[i] = scroll_buf[(scroll_pos + i) % scroll_len];
    }
    buf[16] = '\0';
}
