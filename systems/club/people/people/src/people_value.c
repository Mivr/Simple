#include <string.h>

#include "systems/club/people/people/src/people_internal.h"

enum { EMAIL_MIN_BYTES = 3, ASCII_SPACE = 0x20, ASCII_LAST_PRINTABLE = 0x7E, ASCII_DELETE = 0x7F };

static size_t utf8_sequence_length(const uint8_t *p, size_t n) {
    uint8_t lo = 0x80, hi = 0xBF;
    size_t len, i;
    if (p[0] < 0x80) return 1;
    if (p[0] >= 0xC2 && p[0] <= 0xDF) {
        len = 2;
    } else if (p[0] >= 0xE0 && p[0] <= 0xEF) {
        len = 3;
        if (p[0] == 0xE0) lo = 0xA0;
        if (p[0] == 0xED) hi = 0x9F;
    } else if (p[0] >= 0xF0 && p[0] <= 0xF4) {
        len = 4;
        if (p[0] == 0xF0) lo = 0x90;
        if (p[0] == 0xF4) hi = 0x8F;
    } else {
        return 0;
    }
    if (len > n || p[1] < lo || p[1] > hi) return 0;
    for (i = 2; i < len; i++) {
        if (p[i] < 0x80 || p[i] > 0xBF) return 0;
    }
    return len;
}

static bool is_control(uint8_t c) {
    return c < ASCII_SPACE || c == ASCII_DELETE;
}

static bool utf8_without_control(const uint8_t *p, size_t n) {
    size_t at = 0;
    while (at < n) {
        size_t len;
        if (is_control(p[at])) return false;
        len = utf8_sequence_length(p + at, n - at);
        if (len == 0) return false;
        at += len;
    }
    return true;
}

bool people_name_ok(core_str_t name) {
    const uint8_t *p = (const uint8_t *)name.ptr;
    if (p == NULL || name.len == 0 || name.len > PEOPLE_NAME_BYTES) return false;
    if (p[0] == ASCII_SPACE || p[name.len - 1u] == ASCII_SPACE) return false;
    return utf8_without_control(p, name.len);
}

static bool is_email_byte(uint8_t c) {
    return c > ASCII_SPACE && c <= ASCII_LAST_PRINTABLE;
}

bool people_email_ok(core_str_t email) {
    size_t i, ats = 0;
    if (email.ptr == NULL || email.len < EMAIL_MIN_BYTES || email.len > PEOPLE_EMAIL_BYTES) return false;
    for (i = 0; i < email.len; i++) {
        if (!is_email_byte((uint8_t)email.ptr[i])) return false;
        if (email.ptr[i] == '@') ats++;
    }
    return ats == 1 && email.ptr[0] != '@' && email.ptr[email.len - 1u] != '@';
}

static char ascii_lower(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

bool people_email_equal(core_str_t a, core_str_t b) {
    size_t i;
    if (a.len != b.len) return false;
    for (i = 0; i < a.len; i++) {
        if (ascii_lower(a.ptr[i]) != ascii_lower(b.ptr[i])) return false;
    }
    return true;
}

core_str_t people_local_part(core_str_t email) {
    const char *at = email.len == 0 ? NULL : memchr(email.ptr, '@', email.len);
    return (core_str_t){email.ptr, at == NULL ? email.len : (size_t)(at - email.ptr)};
}

core_str_t people_field(const char *field, size_t cap) {
    const char *nul = memchr(field, 0, cap);
    return (core_str_t){field, nul == NULL ? cap : (size_t)(nul - field)};
}

bool people_field_padded(const char *field, size_t cap) {
    size_t i;
    for (i = people_field(field, cap).len; i < cap; i++) {
        if (field[i] != 0) return false;
    }
    return true;
}
