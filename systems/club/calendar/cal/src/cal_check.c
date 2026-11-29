#include <string.h>

#include "systems/club/calendar/cal/src/cal_check.h"

enum { STATUS_LAST = 4, KIND_LAST = 3, FLAGS_KNOWN = 0x01 };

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

static bool all_zero(const uint8_t *p, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] != 0) return false;
    }
    return true;
}

bool cal_text_is_valid(const char *text, size_t n) {
    const uint8_t *p = (const uint8_t *)text;
    const uint8_t *nul = memchr(p, 0, n);
    size_t len = nul == NULL ? n : (size_t)(nul - p);
    return all_zero(p + len, n - len) && utf8_is_valid(p, len);
}

static bool brand_is_set(const cal_slice_t *s, uint8_t brand) {
    return brand >= 1 && brand <= CAL_BRANDS_CAP && s->brand[brand - 1u].brand == brand;
}

static bool co_organizers_are_set(const cal_slice_t *s, uint8_t extra) {
    uint8_t b;
    for (b = 1; b <= CAL_BRANDS_CAP; b++) {
        bool co_organizes = ((extra >> (b - 1u)) & 1u) != 0;
        if (co_organizes && !brand_is_set(s, b)) return false;
    }
    return true;
}

uint8_t cal_core_problem(const cal_slice_t *s, const cal_event_core_t *c) {
    if (!brand_is_set(s, c->brand) || !co_organizers_are_set(s, c->extra_brands)) return CAL_REJECT_BAD_BRAND;
    if (c->end_utc < c->start_utc) return CAL_REJECT_BAD_TIME;
    if (!all_zero(c->reserved, sizeof c->reserved)) return CAL_REJECT_BAD_TEXT;
    if (c->status > STATUS_LAST || c->kind > KIND_LAST || (c->flags & ~FLAGS_KNOWN) != 0) return CAL_REJECT_BAD_TEXT;
    return CAL_VALID;
}

uint8_t cal_brand_problem(const cal_brand_t *b) {
    if (b->brand == 0 || b->brand > CAL_BRANDS_CAP) return CAL_REJECT_BAD_BRAND;
    if (!all_zero(b->reserved, sizeof b->reserved)) return CAL_REJECT_BAD_TEXT;
    if (!cal_text_is_valid(b->name, sizeof b->name)) return CAL_REJECT_BAD_TEXT;
    if (!cal_text_is_valid(b->url_base, sizeof b->url_base)) return CAL_REJECT_BAD_TEXT;
    return CAL_VALID;
}
