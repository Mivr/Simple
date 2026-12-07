#include <string.h>

#include "lib/fmt/httpsrv/src/internal.h"

enum { HEX_LETTER_VALUE_FIRST = 10 };

static bool is_alnum(unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool is_one_of(unsigned char c, const char *set) {
    return c != 0 && memchr(set, c, strlen(set)) != NULL;
}

static unsigned char lower(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + ('a' - 'A')) : c;
}

bool hs_is_tchar(unsigned char c) {
    return is_alnum(c) || is_one_of(c, "!#$%&'*+-.^_`|~");
}

bool hs_is_text(unsigned char c) {
    return c == '\t' || (c >= HTTP_CONTROL_LIMIT && c != HTTP_DELETE_CHARACTER);
}

bool hs_is_ows(unsigned char c) {
    return c == ' ' || c == '\t';
}

bool hs_is_target_char(unsigned char c) {
    return is_alnum(c) || is_one_of(c, "-._~:/?[]@!$&'()*+,;=%");
}

bool hs_is_host_char(unsigned char c) {
    return is_alnum(c) || is_one_of(c, "-._~!$&'()*+,;=%:[]");
}

int hs_hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_VALUE_FIRST;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_VALUE_FIRST;
    }
    return -1;
}

size_t hs_span(const char *buf, size_t at, size_t end, hs_class_fn *in_class) {
    while (at < end && in_class((unsigned char)buf[at])) {
        at++;
    }
    return at;
}

core_str_t hs_view(const char *buf, size_t start, size_t end) {
    return (core_str_t){buf + start, end - start};
}

core_str_t hs_trim_ows(core_str_t s) {
    size_t start = hs_span(s.ptr, 0, s.len, hs_is_ows);
    size_t end = s.len;
    while (end > start && hs_is_ows((unsigned char)s.ptr[end - 1])) {
        end--;
    }
    return hs_view(s.ptr, start, end);
}

bool hs_eq_nocase(core_str_t a, core_str_t b) {
    if (a.len != b.len) {
        return false;
    }
    for (size_t i = 0; i < a.len; i++) {
        if (lower((unsigned char)a.ptr[i]) != lower((unsigned char)b.ptr[i])) {
            return false;
        }
    }
    return true;
}

bool hs_is_named(core_str_t a, const char *name) {
    return hs_eq_nocase(a, core_str_from_cstr(name));
}

bool hs_next_element(core_str_t list, size_t *at, core_str_t *element) {
    while (*at < list.len) {
        size_t start = *at;
        const char *comma = memchr(list.ptr + start, ',', list.len - start);
        size_t end = comma != NULL ? (size_t)(comma - list.ptr) : list.len;
        *at = comma != NULL ? end + 1 : list.len;
        *element = hs_trim_ows(hs_view(list.ptr, start, end));
        if (element->len > 0) {
            return true;
        }
    }
    return false;
}

httpsrv_rc_t hs_find_line(const char *buf, size_t start, size_t limit, hs_line_t *line) {
    const char *lf = limit > start ? memchr(buf + start, '\n', limit - start) : NULL;
    if (lf == NULL) {
        return HTTPSRV_NEED_MORE;
    }
    size_t at = (size_t)(lf - buf);
    if (at == start || buf[at - 1] != '\r') {
        return HTTPSRV_BAD_REQUEST;
    }
    *line = (hs_line_t){start, at - 1, at + 1};
    return HTTPSRV_DONE;
}

bool hs_field_syntax(const char *buf, hs_line_t line, core_str_t *name, core_str_t *value) {
    size_t colon = hs_span(buf, line.start, line.end, hs_is_tchar);
    if (colon == line.start || colon == line.end || buf[colon] != ':') {
        return false;
    }
    if (hs_span(buf, colon + 1, line.end, hs_is_text) != line.end) {
        return false;
    }
    *name = hs_view(buf, line.start, colon);
    *value = hs_trim_ows(hs_view(buf, colon + 1, line.end));
    return true;
}
