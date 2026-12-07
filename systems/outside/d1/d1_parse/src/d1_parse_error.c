#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum { ANY_KIND = 0, CLIENT_FIRST = 400, CLIENT_LAST = 499, CODE_DIGITS_MAX = 10, DECIMAL = 10 };

static const int64_t code_max = 999999999;

typedef struct error_row {
    const char *pattern;
    uint8_t kind;
    uint8_t verdict;
    const char *reason;
} error_row;

static const error_row error_rows[D1_PARSE_ERROR_ROWS] = {
    {"UNIQUE constraint failed: reservations.event_id, reservations.table_id", ANY_KIND, D1_DONE_FAILED,
     "website: table taken"},
    {"UNIQUE constraint failed: reservations.event_id, reservations.normalized_email", ANY_KIND, D1_DONE_FAILED,
     "website: guest already booked"},
    {"UNIQUE constraint failed: reservations.manage_token", ANY_KIND, D1_DONE_FAILED, "website: manage token clash"},
    {"UNIQUE constraint failed: reservations.id", RESERVATIONS_KIND_BOOK, D1_DONE_UNSURE, ""},
    {"FOREIGN KEY constraint failed", ANY_KIND, D1_DONE_FAILED, "website: no such event"},
    {"CHECK constraint failed", ANY_KIND, D1_DONE_FAILED, "website: value refused"},
    {"NOT NULL constraint failed", ANY_KIND, D1_DONE_FAILED, "website: value missing"},
};

static const char refused[] = "website: refused";
static const char code_open[] = " (code ";

size_t d1_parse_error_row(core_str_t message, uint8_t kind) {
    if (message.ptr == NULL) return D1_PARSE_ERROR_ROWS;
    for (size_t row = 0; row < D1_PARSE_ERROR_ROWS; row++) {
        bool kind_fits = error_rows[row].kind == ANY_KIND || error_rows[row].kind == kind;
        if (kind_fits && core_str_find(message, core_str_from_cstr(error_rows[row].pattern)) != CORE_NPOS) return row;
    }
    return D1_PARSE_ERROR_ROWS;
}

static size_t put_code(char *out, int64_t code) {
    char digits[CODE_DIGITS_MAX];
    size_t count = 0, len = 0;
    do {
        digits[count++] = (char)('0' + code % DECIMAL);
        code /= DECIMAL;
    } while (code > 0);
    while (count > 0) out[len++] = digits[--count];
    return len;
}

static void refused_reason(int64_t code, char reason[D1_PARSE_REASON_BYTES]) {
    size_t len = sizeof refused - 1;
    memcpy(reason, refused, len);
    if (code < 0 || code > code_max) return;
    memcpy(reason + len, code_open, sizeof code_open - 1);
    len += sizeof code_open - 1;
    len += put_code(reason + len, code);
    reason[len] = ')';
}

uint8_t d1_parse_error_verdict(size_t row, int64_t code, uint16_t http_status, char reason[D1_PARSE_REASON_BYTES]) {
    memset(reason, 0, D1_PARSE_REASON_BYTES);
    if (row < D1_PARSE_ERROR_ROWS) {
        memcpy(reason, error_rows[row].reason, strlen(error_rows[row].reason));
        return error_rows[row].verdict;
    }
    if (http_status < CLIENT_FIRST || http_status > CLIENT_LAST) return D1_DONE_NONE;
    refused_reason(code, reason);
    return D1_DONE_FAILED;
}
