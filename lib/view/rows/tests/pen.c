#include "lib/view/rows/tests/pen.h"

#include <string.h>

enum { PEN_SPACES = 64 };

static const char pen_blank[PEN_SPACES + 1] = "                                                                ";

static uint32_t pen_digits(uint64_t value) {
    uint32_t count = 1;
    for (uint64_t rest = value; rest >= 10u; rest /= 10u) count++;
    return count;
}

uint32_t pen_cents_width(int64_t cents) {
    uint64_t magnitude = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    return (cents < 0 ? 1u : 0u) + pen_digits(magnitude / 100u) + 3u;
}

void pen_literal(kit_pen *pen, const char *literal) {
    rows_literal(pen->builder, literal);
    pen->shown += (uint32_t)strlen(literal);
}

void pen_text(kit_pen *pen, uint8_t key, core_str_t text) {
    rows_text(pen->builder, key, text);
    pen->shown += (uint32_t)text.len;
}

void pen_unsigned(kit_pen *pen, uint8_t key, uint64_t value) {
    rows_unsigned(pen->builder, key, value);
    pen->shown += pen_digits(value);
}

void pen_cents(kit_pen *pen, uint8_t key, int64_t cents) {
    rows_cents(pen->builder, key, cents);
    pen->shown += pen_cents_width(cents);
}

void pen_spaces(kit_pen *pen, uint32_t count) {
    uint32_t shown = count < PEN_SPACES ? count : PEN_SPACES;
    pen_literal(pen, pen_blank + (PEN_SPACES - shown));
}

kit_pen_mark pen_mark(const kit_pen *pen) {
    return (kit_pen_mark){.builder = *pen->builder, .shown = pen->shown};
}

void pen_restore(kit_pen *pen, const kit_pen_mark *mark) {
    *pen->builder = mark->builder;
    pen->shown = mark->shown;
}
