/* lib/fmt/httpresp/src/status.c: the status line, moved from lib/fmt/httpresp/src/header.c. */
#include <string.h>

#include "lib/fmt/httphdr/httphdr.h"
#include "lib/fmt/httpresp/src/internal.h"

enum {
    VERSION_PREFIX_LENGTH = sizeof "HTTP/1." - 1,
    MINOR_VERSION_AT = VERSION_PREFIX_LENGTH,
    CODE_SEPARATOR_AT = MINOR_VERSION_AT + 1,
    CODE_AT = CODE_SEPARATOR_AT + 1,
    CODE_TENS_AT = CODE_AT + 1,
    CODE_UNITS_AT = CODE_TENS_AT + 1,
    CODE_END = CODE_UNITS_AT + 1,
    REASON_AT = CODE_END + 1,
    DECIMAL_BASE = 10,
    CODE_HUNDREDS_WEIGHT = DECIMAL_BASE * DECIMAL_BASE
};

/* "HTTP/1.0 " or "HTTP/1.1 " at the start of a line of n >= 12 bytes. */
static bool status_prefix_ok(const unsigned char *l, size_t n) {
    return n >= CODE_END && memcmp(l, "HTTP/1.", VERSION_PREFIX_LENGTH) == 0 &&
           (l[MINOR_VERSION_AT] == '0' || l[MINOR_VERSION_AT] == '1') && l[CODE_SEPARATOR_AT] == ' ';
}

static bool is_digit_byte(unsigned char c) {
    return c >= '0' && c <= '9';
}

/* The three digits at l[9..11] as a code in 200..599 (first digit 2..5), stored in *code; false otherwise. */
static bool status_code(const unsigned char *l, int *code) {
    if (l[CODE_AT] < '2' || l[CODE_AT] > '5' || !is_digit_byte(l[CODE_TENS_AT]) || !is_digit_byte(l[CODE_UNITS_AT])) {
        return false;
    }
    *code = (l[CODE_AT] - '0') * CODE_HUNDREDS_WEIGHT + (l[CODE_TENS_AT] - '0') * DECIMAL_BASE + (l[CODE_UNITS_AT] - '0');
    return true;
}

/* After the code: either nothing or " <reason text>". */
static bool reason_ok(const unsigned char *l, size_t n) {
    return n <= CODE_END || (l[CODE_END] == ' ' && http_text_ok(l + REASON_AT, n - REASON_AT));
}

http_status_t http_status_line(http_parser_t *p, size_t n, http_event_t *ev) {
    const unsigned char *l = p->line;
    int code;
    size_t skip;
    if (!status_prefix_ok(l, n) || !status_code(l, &code) || !reason_ok(l, n)) {
        return HTTP_E_STATUS_LINE;
    }
    skip = (n > CODE_END) ? 1u : 0u; /* the single SP before a reason */
    ev->kind = HTTP_EV_STATUS;
    ev->status = code;
    ev->minor = l[MINOR_VERSION_AT] - '0';
    ev->reason = (core_str_t){(const char *)l + CODE_END + skip, n - CODE_END - skip};
    p->status = code;
    p->flags = (l[MINOR_VERSION_AT] == '1') ? (p->flags | HTTP_F_MINOR1) : (p->flags & ~HTTP_F_MINOR1);
    p->state = HTTP_ST_HEADERS;
    return HTTP_OK;
}

