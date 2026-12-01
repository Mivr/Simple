#ifndef MONTHEND_H
#define MONTHEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    MONTHEND_MONTHS_CAP = 240,
    MONTHEND_MARKS_CAP = 2048,
    MONTHEND_CLASSES_CAP = 512,
    MONTHEND_NOTE_BYTES = 48,
    MONTHEND_REOPEN_NOTE_BYTES = 56,
    MONTHEND_EIK_BYTES = 13,
    MONTHEND_ITEMS = 9,
    MONTHEND_CLASSES = 9,
    MONTHEND_ACCOUNT_SUBJECT_MAX = 16,
    MONTHEND_DEVICE_SUBJECT_MAX = 8,
    MONTHEND_CLOSE_FROM_DAY = 8,
    MONTHEND_DAY_MIN = 10957,
    MONTHEND_DAY_MAX = 47481,
    MONTHEND_MAX_EMIT = 1,
    MONTHEND_TYPE_VERSION = 1,
    MONTHEND_SLICE = CLUB_SLICE_BOOKS + 3
};

enum {
    MONTHEND_MARK = CLUB_BASE_BOOKS + CLUB_COMMANDS_AT + 0x30,
    MONTHEND_CLOSE,
    MONTHEND_REOPEN,
    MONTHEND_PUT_CLASS,
    MONTHEND_MARKED = CLUB_BASE_BOOKS + CLUB_FACTS_AT + 0x30,
    MONTHEND_CLOSED,
    MONTHEND_REOPENED,
    MONTHEND_CLASS_SET,
    MONTHEND_REJECTED
};

typedef enum {
    MONTHEND_ITEM_STATEMENTS = 1,
    MONTHEND_ITEM_FISCAL = 2,
    MONTHEND_ITEM_INVOICES = 3,
    MONTHEND_ITEM_BANK_MATCHED = 4,
    MONTHEND_ITEM_CASH = 5,
    MONTHEND_ITEM_SHIFTS = 6,
    MONTHEND_ITEM_PAPER_INVOICES_SCANNED = 7,
    MONTHEND_ITEM_UNDOCUMENTED_REVIEWED = 8,
    MONTHEND_ITEM_PACKAGE_SENT = 9
} monthend_item_t;

typedef enum { MONTHEND_CONFIRM = 1, MONTHEND_WAIVE = 2, MONTHEND_WITHDRAW = 3 } monthend_action_t;

typedef enum { MONTHEND_REPORT_BOTH = 0, MONTHEND_REPORT_PAYMENTS = 1, MONTHEND_REPORT_VAT = 2 } monthend_report_t;

typedef enum { MONTHEND_STATE_OPEN = 1, MONTHEND_STATE_CLOSED = 2 } monthend_state_t;

typedef enum {
    MONTHEND_CLASS_NONE = 0,
    MONTHEND_CLASS_STOCK = 1,
    MONTHEND_CLASS_RENT = 2,
    MONTHEND_CLASS_UTILITIES = 3,
    MONTHEND_CLASS_SECURITY = 4,
    MONTHEND_CLASS_SERVICES = 5,
    MONTHEND_CLASS_MARKETING = 6,
    MONTHEND_CLASS_EQUIPMENT = 7,
    MONTHEND_CLASS_FEES = 8,
    MONTHEND_CLASS_OTHER = 9
} monthend_class_kind_t;

typedef enum {
    MONTHEND_REJECT_BAD_FIELD = 1,
    MONTHEND_REJECT_BAD_MONTH = 2,
    MONTHEND_REJECT_UNKNOWN = 3,
    MONTHEND_REJECT_CLOSED = 4,
    MONTHEND_REJECT_NOT_CLOSED = 5,
    MONTHEND_REJECT_ALREADY = 6,
    MONTHEND_REJECT_TOO_EARLY = 7,
    MONTHEND_REJECT_NOT_MARKED = 8,
    MONTHEND_REJECT_FULL = 9
} monthend_reject_t;

typedef struct {
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint32_t person;
    uint32_t reserved2;
    int64_t decided_utc;
    char note[MONTHEND_NOTE_BYTES];
} monthend_mark_t;

typedef struct {
    int64_t bank_net_cents;
    int64_t cash_net_cents;
    int64_t invoices_euro_cents;
    int64_t receipts_cents;
    int64_t fiscal_cents;
    int64_t undocumented_cents;
    int64_t shift_pay_cents;
} monthend_figures_t;

typedef struct {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    monthend_figures_t figures;
} monthend_close_t;

typedef struct {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    char note[MONTHEND_REOPEN_NOTE_BYTES];
} monthend_reopen_t;

typedef struct {
    char eik[MONTHEND_EIK_BYTES];
    uint8_t class;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
} monthend_class_t;

typedef struct {
    int32_t month_day;
    uint16_t command;
    uint8_t reason;
    uint8_t item;
    uint8_t reserved[8];
} monthend_rejected_t;

typedef struct {
    int32_t month_day;
    uint8_t state;
    uint8_t closes;
    uint8_t reopens;
    uint8_t reserved;
    uint32_t closed_by;
    uint32_t reopened_by;
    int64_t closed_utc;
    int64_t reopened_utc;
    monthend_figures_t figures;
    uint8_t reserved2[8];
} monthend_month_t;

typedef struct {
    monthend_month_t months[MONTHEND_MONTHS_CAP];
    monthend_mark_t marks[MONTHEND_MARKS_CAP];
    monthend_class_t classes[MONTHEND_CLASSES_CAP];
    uint32_t n_months;
    uint32_t n_marks;
    uint32_t n_classes;
    uint32_t n_rejected;
} monthend_slice_t;

_Static_assert(sizeof(monthend_mark_t) == 72, "MONTHEND_MARK / MONTHEND_MARKED payload is 72 bytes");
_Static_assert(offsetof(monthend_mark_t, item) == 4, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, action) == 5, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, subject) == 6, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, report) == 7, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, person) == 8, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, reserved2) == 12, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, decided_utc) == 16, "monthend_mark_t has no implicit padding");
_Static_assert(offsetof(monthend_mark_t, note) == 24, "monthend_mark_t has no implicit padding");
_Static_assert(sizeof(monthend_figures_t) == 56, "the month's figures are 56 bytes");
_Static_assert(sizeof(monthend_close_t) == 72, "MONTHEND_CLOSE / MONTHEND_CLOSED payload is 72 bytes");
_Static_assert(offsetof(monthend_close_t, person) == 4, "monthend_close_t has no implicit padding");
_Static_assert(offsetof(monthend_close_t, decided_utc) == 8, "monthend_close_t has no implicit padding");
_Static_assert(offsetof(monthend_close_t, figures) == 16, "monthend_close_t has no implicit padding");
_Static_assert(sizeof(monthend_reopen_t) == 72, "MONTHEND_REOPEN / MONTHEND_REOPENED payload is 72 bytes");
_Static_assert(offsetof(monthend_reopen_t, person) == 4, "monthend_reopen_t has no implicit padding");
_Static_assert(offsetof(monthend_reopen_t, decided_utc) == 8, "monthend_reopen_t has no implicit padding");
_Static_assert(offsetof(monthend_reopen_t, note) == 16, "monthend_reopen_t has no implicit padding");
_Static_assert(sizeof(monthend_class_t) == 24, "MONTHEND_PUT_CLASS / MONTHEND_CLASS_SET payload is 24 bytes");
_Static_assert(offsetof(monthend_class_t, class) == 13, "monthend_class_t has no implicit padding");
_Static_assert(offsetof(monthend_class_t, reserved) == 14, "monthend_class_t has no implicit padding");
_Static_assert(offsetof(monthend_class_t, person) == 16, "monthend_class_t has no implicit padding");
_Static_assert(offsetof(monthend_class_t, reserved2) == 20, "monthend_class_t has no implicit padding");
_Static_assert(sizeof(monthend_rejected_t) == 16, "MONTHEND_REJECTED payload is 16 bytes");
_Static_assert(offsetof(monthend_rejected_t, command) == 4, "monthend_rejected_t has no implicit padding");
_Static_assert(offsetof(monthend_rejected_t, reason) == 6, "monthend_rejected_t has no implicit padding");
_Static_assert(offsetof(monthend_rejected_t, item) == 7, "monthend_rejected_t has no implicit padding");
_Static_assert(offsetof(monthend_rejected_t, reserved) == 8, "monthend_rejected_t has no implicit padding");
_Static_assert(sizeof(monthend_month_t) == 96, "a month row is 96 bytes");
_Static_assert(offsetof(monthend_month_t, state) == 4, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, closed_by) == 8, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, reopened_by) == 12, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, closed_utc) == 16, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, reopened_utc) == 24, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, figures) == 32, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_month_t, reserved2) == 88, "monthend_month_t has no implicit padding");
_Static_assert(offsetof(monthend_slice_t, marks) == 23040, "monthend_slice_t has no implicit padding");
_Static_assert(offsetof(monthend_slice_t, classes) == 170496, "monthend_slice_t has no implicit padding");
_Static_assert(offsetof(monthend_slice_t, n_months) == 182784, "monthend_slice_t has no implicit padding");
_Static_assert(sizeof(monthend_slice_t) == 182800, "the monthend slice is 182,800 bytes");
_Static_assert(MONTHEND_MARK == 0x1030, "monthend commands are 0x1030..0x1033");
_Static_assert(MONTHEND_PUT_CLASS == 0x1033, "monthend commands are 0x1030..0x1033");
_Static_assert(MONTHEND_MARKED == 0x1070, "monthend facts are 0x1070..0x1074");
_Static_assert(MONTHEND_REJECTED == 0x1074, "monthend facts are 0x1070..0x1074");
_Static_assert(MONTHEND_SLICE == 59, "MONTHEND_SLICE is CLUB_SLICE_BOOKS + 3");

extern const ev_type_t monthend_types[];
extern const size_t monthend_n_types;
extern const club_module_t monthend_module;

void monthend_fold(void *slice, const ev_t *event);
void monthend_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool monthend_month_closed(const monthend_slice_t *slice, int32_t day);
const monthend_month_t *monthend_month(const monthend_slice_t *slice, int32_t month_day);
const monthend_mark_t *monthend_mark(const monthend_slice_t *slice, int32_t month_day, uint8_t item, uint8_t subject,
                                     uint8_t report);
uint8_t monthend_class(const monthend_slice_t *slice, core_str_t eik);

core_str_t monthend_item_name(uint8_t item);
bool monthend_item_from_name(core_str_t name, uint8_t *item);
core_str_t monthend_class_name(uint8_t class_kind);
bool monthend_class_from_name(core_str_t name, uint8_t *class_kind);
#endif
