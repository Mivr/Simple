/* lib/fmt/httpresp/src/status.c: the status line, moved from lib/fmt/httpresp/src/header.c. */
#include <string.h>

#include "lib/fmt/httphdr/httphdr.h"
#include "lib/fmt/httpresp/src/internal.h"

/* "HTTP/1.0 " or "HTTP/1.1 " at the start of a line of n >= 12 bytes. */
static bool status_prefix_ok(const unsigned char *l, size_t n) {
    return n >= 12 && memcmp(l, "HTTP/1.", 7) == 0 && (l[7] == '0' || l[7] == '1') && l[8] == ' ';
}

static bool is_digit_byte(unsigned char c) {
    return c >= '0' && c <= '9';
}

/* The three digits at l[9..11] as a code in 200..599 (first digit 2..5), stored in *code; false otherwise. */
static bool status_code(const unsigned char *l, int *code) {
    if (l[9] < '2' || l[9] > '5' || !is_digit_byte(l[10]) || !is_digit_byte(l[11])) {
        return false;
    }
    *code = (l[9] - '0') * 100 + (l[10] - '0') * 10 + (l[11] - '0');
    return true;
}

/* After the code: either nothing or " <reason text>". */
static bool reason_ok(const unsigned char *l, size_t n) {
    return n <= 12 || (l[12] == ' ' && http_text_ok(l + 13, n - 13));
}

http_status_t http_status_line(http_parser_t *p, size_t n, http_event_t *ev) {
    const unsigned char *l = p->line;
    int code;
    size_t skip;
    if (!status_prefix_ok(l, n) || !status_code(l, &code) || !reason_ok(l, n)) {
        return HTTP_E_STATUS_LINE;
    }
    skip = (n > 12) ? 1u : 0u; /* the single SP before a reason */
    ev->kind = HTTP_EV_STATUS;
    ev->status = code;
    ev->minor = l[7] - '0';
    ev->reason = (core_str_t){(const char *)l + 12 + skip, n - 12 - skip};
    p->status = code;
    p->flags = (l[7] == '1') ? (p->flags | HTTP_F_MINOR1) : (p->flags & ~HTTP_F_MINOR1);
    p->state = HTTP_ST_HEADERS;
    return HTTP_OK;
}

