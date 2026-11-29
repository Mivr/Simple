#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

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

static bool utf8_is_valid(const uint8_t *p, size_t n) {
    size_t at = 0;
    while (at < n) {
        size_t len = utf8_sequence_length(p + at, n - at);
        if (len == 0) return false;
        at += len;
    }
    return true;
}

static bool has_control(const uint8_t *p, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] < SHIFTS_TEXT_FIRST || p[i] == SHIFTS_TEXT_DEL) return true;
    }
    return false;
}

bool shifts_all_zero(const void *p, size_t n) {
    const uint8_t *b = p;
    size_t i;
    for (i = 0; i < n; i++) {
        if (b[i] != 0) return false;
    }
    return true;
}

size_t shifts_text_len(const char *text, size_t cap) {
    const char *nul = memchr(text, 0, cap);
    return nul == NULL ? cap : (size_t)(nul - text);
}

bool shifts_text_ok(const char *text, size_t n) {
    const uint8_t *p = (const uint8_t *)text;
    size_t len = shifts_text_len(text, n);
    return shifts_all_zero(p + len, n - len) && !has_control(p, len) && utf8_is_valid(p, len);
}

bool shifts_name_ok(const char *name, size_t n) {
    size_t len = shifts_text_len(name, n);
    if (len == 0 || !shifts_text_ok(name, n)) return false;
    if (memchr(name, '|', len) != NULL) return false;
    return name[0] != ' ' && name[len - 1] != ' ';
}

static char lower_ascii(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

bool shifts_same_name(const char *a, size_t a_len, const char *b, size_t b_len) {
    size_t i;
    if (a_len != b_len) return false;
    for (i = 0; i < a_len; i++) {
        if (lower_ascii(a[i]) != lower_ascii(b[i])) return false;
    }
    return true;
}
