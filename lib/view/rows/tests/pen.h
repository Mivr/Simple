#ifndef LIB_VIEW_ROWS_TESTS_PEN_H
#define LIB_VIEW_ROWS_TESTS_PEN_H

#include <stdint.h>

#include "lib/view/rows/rows.h"

typedef struct {
    rows *builder;
    uint32_t shown;
} kit_pen;

typedef struct {
    rows builder;
    uint32_t shown;
} kit_pen_mark;

void pen_literal(kit_pen *pen, const char *literal);
void pen_text(kit_pen *pen, uint8_t key, core_str_t text);
void pen_unsigned(kit_pen *pen, uint8_t key, uint64_t value);
void pen_cents(kit_pen *pen, uint8_t key, int64_t cents);
void pen_spaces(kit_pen *pen, uint32_t count);
uint32_t pen_cents_width(int64_t cents);
kit_pen_mark pen_mark(const kit_pen *pen);
void pen_restore(kit_pen *pen, const kit_pen_mark *mark);

#endif
