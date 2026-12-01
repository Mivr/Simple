#include "systems/club/books/monthend/monthend.h"

static core_str_t monthend_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool monthend_month_closed(const monthend_slice_t *slice, int32_t day) {
    (void)slice;
    (void)day;
    return false;
}

const monthend_month_t *monthend_month(const monthend_slice_t *slice, int32_t month_day) {
    (void)slice;
    (void)month_day;
    return NULL;
}

const monthend_mark_t *monthend_mark(const monthend_slice_t *slice, int32_t month_day, uint8_t item, uint8_t subject,
                                     uint8_t report) {
    (void)slice;
    (void)month_day;
    (void)item;
    (void)subject;
    (void)report;
    return NULL;
}

uint8_t monthend_class(const monthend_slice_t *slice, core_str_t eik) {
    (void)slice;
    (void)eik;
    return 0;
}

core_str_t monthend_item_name(uint8_t item) {
    (void)item;
    return monthend_no_text();
}

bool monthend_item_from_name(core_str_t name, uint8_t *item) {
    (void)name;
    (void)item;
    return false;
}

core_str_t monthend_class_name(uint8_t class_kind) {
    (void)class_kind;
    return monthend_no_text();
}

bool monthend_class_from_name(core_str_t name, uint8_t *class_kind) {
    (void)name;
    (void)class_kind;
    return false;
}
