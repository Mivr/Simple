#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_MONTHEND_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_MONTHEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"

enum {
    MONTHEND_MONTHS_CAP = 240,
    MONTHEND_MARKS_CAP = 2048,
    MONTHEND_CLASSES_CAP = 512,
    MONTHEND_NOTE_BYTES = BOOKS_MARK_NOTE_MAX,
    MONTHEND_REOPEN_NOTE_BYTES = BOOKS_REOPEN_NOTE_MAX,
    MONTHEND_EIK_BYTES = BOOKS_EIK_MAX,
    MONTHEND_ITEMS = 9,
    MONTHEND_CLASSES = 9,
    MONTHEND_ACCOUNT_SUBJECT_MAX = 16,
    MONTHEND_DEVICE_SUBJECT_MAX = 8,
    MONTHEND_CLOSE_FROM_DAY = 8,
    MONTHEND_UTC_OFFSET_S = 7200,
    MONTHEND_STATE_OPEN = 1,
    MONTHEND_STATE_CLOSED = 2,
    MONTHEND_EMIT = 0,
    MONTHEND_SAME = 254,
    MONTHEND_UNCHECKED = 255,
    MONTHEND_MONTHS_BYTES = 182800,
    MONTHEND_ANSWERED_BYTES = 120
};

typedef struct monthend_mark_row {
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint32_t person;
    uint32_t reserved2;
    int64_t decided_utc;
    char note[MONTHEND_NOTE_BYTES];
} monthend_mark_row;

typedef struct monthend_month_row {
    int32_t month_day;
    uint8_t state;
    uint8_t closes;
    uint8_t reopens;
    uint8_t reserved;
    uint32_t closed_by;
    uint32_t reopened_by;
    int64_t closed_utc;
    int64_t reopened_utc;
    books_month_figures figures;
    uint8_t reserved2[8];
} monthend_month_row;

typedef struct monthend_class_row {
    char eik[MONTHEND_EIK_BYTES];
    uint8_t supplier_class;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
} monthend_class_row;

typedef struct monthend_months {
    monthend_month_row months[MONTHEND_MONTHS_CAP];
    monthend_mark_row marks[MONTHEND_MARKS_CAP];
    monthend_class_row classes[MONTHEND_CLASSES_CAP];
    uint32_t n_months;
    uint32_t n_marks;
    uint32_t n_classes;
    uint32_t n_rejected;
} monthend_months;

typedef struct monthend_state {
    monthend_months months;
} monthend_state;

_Static_assert(sizeof(monthend_mark_row) == 72, "a mark row is 72 bytes, the old monthend_mark_t");
_Static_assert(offsetof(monthend_mark_row, decided_utc) == 16, "the decided time follows the person");
_Static_assert(offsetof(monthend_mark_row, note) == 24, "the note follows the decided time");
_Static_assert(sizeof(monthend_month_row) == 96, "a month row is 96 bytes");
_Static_assert(offsetof(monthend_month_row, figures) == 32, "the figures follow the two times");
_Static_assert(sizeof(monthend_class_row) == 24, "a class row is 24 bytes, the class fact");
_Static_assert(sizeof(monthend_class_row) == sizeof(books_monthend_class_set), "a class row is the class fact");
_Static_assert(offsetof(monthend_months, marks) == 23040, "the marks follow 240 months");
_Static_assert(offsetof(monthend_months, classes) == 170496, "the classes follow 2,048 marks");
_Static_assert(sizeof(monthend_months) == MONTHEND_MONTHS_BYTES, "the months selector is the old 182,800-byte slice");
_Static_assert(sizeof(books_answered) == MONTHEND_ANSWERED_BYTES, "the answer's fixed part is 120 bytes");
_Static_assert(sizeof(monthend_state) % EV_ALIGN == 0, "the state keeps 8-byte alignment");

extern const ev_module monthend_module;

uint32_t monthend_months_stored(const monthend_months *months);
uint32_t monthend_marks_stored(const monthend_months *months);
uint32_t monthend_classes_stored(const monthend_months *months);

const monthend_month_row *monthend_month_of(const monthend_months *months, int32_t month_day);
bool monthend_month_closed(const monthend_months *months, int32_t day);
uint32_t monthend_closed_months(const monthend_months *months, int32_t *month_days, uint32_t cap);
const monthend_mark_row *monthend_mark_of(const monthend_months *months, const books_monthend_marked *key);
uint8_t monthend_class_of(const monthend_months *months, core_str_t eik);
uint8_t monthend_class_held(const monthend_months *months, core_str_t eik);
bool monthend_waived(const monthend_months *months, const books_monthend_marked *key);
bool monthend_fiscal_waived(const monthend_months *months, int32_t month_day, uint8_t device, uint8_t kind);

uint8_t monthend_mark_check(const monthend_months *months, const books_monthend_marked *mark, int64_t seconds);
uint8_t monthend_close_check(const monthend_months *months, const books_monthend_closed *closing, int64_t seconds);
uint8_t monthend_reopen_check(const monthend_months *months, const books_monthend_reopened *reopen, int64_t seconds);
uint8_t monthend_class_check(const monthend_months *months, const books_monthend_class_set *entry);
books_monthend_rejected monthend_rejected_of(uint16_t request, int32_t month_day, uint8_t reason, uint8_t item);

core_str_t monthend_item_name(uint8_t item);
bool monthend_item_from_name(core_str_t name, uint8_t *item);
core_str_t monthend_class_name(uint8_t class_kind);
bool monthend_class_from_name(core_str_t name, uint8_t *class_kind);

#endif
