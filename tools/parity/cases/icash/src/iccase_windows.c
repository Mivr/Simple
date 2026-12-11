#include <string.h>

#include "systems/outside/icash/icash_request/icash_request.h"
#include "tools/parity/cases/icash/iccase_windows.h"

enum {
    KIND_COUNT = 2,
    NOT_A_LISTING = -1,
    ESCAPE_BYTES = 3,
    HEX_BASE = 16,
    DECIMAL_BASE = 10,
    NUMBER_DIGITS_MOST = 18,
    ASCII_MOST = 127
};

static const char *const listings[KIND_COUNT] = {" operations-list.normal ", " operations-list.deleted "};

static int kind_of(core_str_t line) {
    for (int kind = 0; kind < KIND_COUNT; kind++) {
        if (core_str_find(line, core_str_from_cstr(listings[kind])) != CORE_NPOS) return kind;
    }
    return NOT_A_LISTING;
}

static core_str_t value_after(core_str_t line, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    size_t start = core_str_find(line, wanted);
    size_t end;
    if (start == CORE_NPOS) return (core_str_t){NULL, 0};
    start += wanted.len;
    end = start;
    while (end < line.len && line.ptr[end] != '&' && line.ptr[end] != ' ') end++;
    return (core_str_t){line.ptr + start, end - start};
}

static int64_t number_of(core_str_t text) {
    int64_t number = 0;
    if (text.len == 0 || text.len > NUMBER_DIGITS_MOST) return 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < '0' || digit > '9') return 0;
        number = number * DECIMAL_BASE + (int64_t)(digit - '0');
    }
    return number;
}

static int hex_value(unsigned char letter) {
    static const char digits[] = "0123456789ABCDEF";
    for (int value = 0; value < HEX_BASE; value++) {
        if ((unsigned char)digits[value] == letter) return value;
    }
    return -1;
}

static int escaped_at(core_str_t text, size_t index) {
    int high;
    int low;
    if (text.len - index < ESCAPE_BYTES) return -1;
    high = hex_value((unsigned char)text.ptr[index + 1u]);
    low = hex_value((unsigned char)text.ptr[index + ESCAPE_BYTES - 1u]);
    if (high < 0 || low < 0) return -1;
    return high * HEX_BASE + low;
}

static bool decoded(core_str_t text, char out[ICASH_REQUEST_LOCAL_TEXT_BYTES]) {
    size_t length = 0;
    for (size_t index = 0; index < text.len; length++) {
        int value = escaped_at(text, index);
        if (length == ICASH_REQUEST_LOCAL_TEXT_BYTES) return false;
        if (text.ptr[index] != '%') {
            out[length] = text.ptr[index++];
            continue;
        }
        if (value < 0 || value > ASCII_MOST) return false;
        out[length] = (char)value;
        index += ESCAPE_BYTES;
    }
    return length == ICASH_REQUEST_LOCAL_TEXT_BYTES;
}

static void check_line(core_str_t line, int64_t last_seen[KIND_COUNT], iccase_windows *windows) {
    int kind = kind_of(line);
    char from[ICASH_REQUEST_LOCAL_TEXT_BYTES];
    char seen[ICASH_REQUEST_LOCAL_TEXT_BYTES];
    int64_t nonce = number_of(value_after(line, "nonce="));
    if (kind == NOT_A_LISTING) return;
    windows->listings++;
    if (nonce == 0 || !decoded(value_after(line, "DateFrom="), from)) {
        windows->unread++;
        return;
    }
    if (last_seen[kind] > 0 && icash_request_local_text(last_seen[kind], seen) == sizeof seen) {
        windows->pairs++;
        if (memcmp(from, seen, sizeof seen) > 0) windows->gaps++;
    }
    last_seen[kind] = nonce;
}

void iccase_windows_check(core_str_t exchanges, iccase_windows *windows) {
    int64_t last_seen[KIND_COUNT] = {0, 0};
    size_t start = 0;
    if (windows == NULL) return;
    memset(windows, 0, sizeof *windows);
    while (start < exchanges.len) {
        size_t end = start;
        while (end < exchanges.len && exchanges.ptr[end] != '\n') end++;
        check_line((core_str_t){exchanges.ptr + start, end - start}, last_seen, windows);
        start = end + 1u;
    }
}
