#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/books/monthend/src/monthend_internal.h"
#include "systems/club/invoices/invoices/invoices.h"

enum { ASCII_SPACE = 0x20, ASCII_DELETE = 0x7F, EIK_SHORT = 9, EIK_LONG = 13 };

const ev_type_t *monthend_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id == type_id) return &monthend_types[row];
    }
    return NULL;
}

bool monthend_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

int32_t monthend_local_day(int64_t utc) {
    return eutime_local_day(utc, CLUB_UTC_OFFSET_S);
}

size_t monthend_text_len(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != '\0') length++;
    return length;
}

static bool printable_utf8(const char *text, size_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    size_t position = 0;
    while (position < length) {
        size_t step;
        if (bytes[position] < ASCII_SPACE || bytes[position] == ASCII_DELETE) return false;
        step = json_utf8_seq_len(bytes + position, length - position);
        if (step == 0) return false;
        position += step;
    }
    return true;
}

static bool text_ok(const char *text, size_t capacity, size_t min_len, size_t max_len) {
    size_t length = monthend_text_len(text, capacity);
    if (length < min_len || length > max_len) return false;
    if (!monthend_all_zero(text + length, capacity - length)) return false;
    return printable_utf8(text, length);
}

static bool month_ok(int32_t month_day, int64_t decided_utc) {
    int32_t decided_month = eutime_month_first(monthend_local_day(decided_utc));
    if (month_day < MONTHEND_DAY_MIN || month_day > MONTHEND_DAY_MAX) return false;
    if (eutime_month_first(month_day) != month_day) return false;
    return decided_month != 0 && month_day <= decided_month;
}

static bool action_fits_item(uint8_t action, uint8_t item) {
    if (item < MONTHEND_ITEM_STATEMENTS || item > MONTHEND_ITEMS) return false;
    if (action == MONTHEND_CONFIRM) return item >= MONTHEND_ITEM_PAPER_INVOICES_SCANNED;
    if (action == MONTHEND_WAIVE) return item <= MONTHEND_ITEM_SHIFTS;
    return action == MONTHEND_WITHDRAW;
}

static uint8_t subject_max(uint8_t item) {
    if (item == MONTHEND_ITEM_STATEMENTS) return MONTHEND_ACCOUNT_SUBJECT_MAX;
    if (item == MONTHEND_ITEM_FISCAL) return MONTHEND_DEVICE_SUBJECT_MAX;
    return 0;
}

static bool subject_ok(const monthend_mark_t *mark) {
    if (mark->subject == 0) return mark->report == MONTHEND_REPORT_BOTH;
    if (mark->action == MONTHEND_CONFIRM || mark->subject > subject_max(mark->item)) return false;
    if (mark->report == MONTHEND_REPORT_BOTH) return true;
    return mark->item == MONTHEND_ITEM_FISCAL && mark->report <= MONTHEND_REPORT_VAT;
}

static bool mark_note_ok(const monthend_mark_t *mark) {
    size_t min_len = mark->action == MONTHEND_WAIVE ? 1u : 0u;
    size_t max_len = mark->action == MONTHEND_WITHDRAW ? 0u : (size_t)MONTHEND_NOTE_BYTES;
    return text_ok(mark->note, sizeof mark->note, min_len, max_len);
}

static bool mark_fields_ok(const monthend_mark_t *mark) {
    if (mark->person == 0 || mark->decided_utc <= 0 || mark->reserved2 != 0) return false;
    return action_fits_item(mark->action, mark->item) && subject_ok(mark) && mark_note_ok(mark);
}

uint8_t monthend_mark_problem(const monthend_mark_t *mark) {
    if (!mark_fields_ok(mark)) return MONTHEND_REJECT_BAD_FIELD;
    if (!month_ok(mark->month_day, mark->decided_utc)) return MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_VALID;
}

uint8_t monthend_close_problem(const monthend_close_t *closing) {
    if (closing->person == 0 || closing->decided_utc <= 0) return MONTHEND_REJECT_BAD_FIELD;
    if (!month_ok(closing->month_day, closing->decided_utc)) return MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_VALID;
}

bool monthend_close_in_time(const monthend_close_t *closing) {
    int32_t first_allowed = eutime_month_next(closing->month_day) + (MONTHEND_CLOSE_FROM_DAY - 1);
    return monthend_local_day(closing->decided_utc) >= first_allowed;
}

uint8_t monthend_reopen_problem(const monthend_reopen_t *reopen) {
    if (reopen->person == 0 || reopen->decided_utc <= 0) return MONTHEND_REJECT_BAD_FIELD;
    if (!text_ok(reopen->note, sizeof reopen->note, 1u, sizeof reopen->note)) return MONTHEND_REJECT_BAD_FIELD;
    if (!month_ok(reopen->month_day, reopen->decided_utc)) return MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_VALID;
}

static bool eik_ok(const char eik[MONTHEND_EIK_BYTES]) {
    size_t length = monthend_text_len(eik, MONTHEND_EIK_BYTES);
    core_str_t text = {eik, length};
    if (length != EIK_SHORT && length != EIK_LONG) return false;
    if (!monthend_all_zero(eik + length, MONTHEND_EIK_BYTES - length)) return false;
    return invoices_eik_valid(text);
}

bool monthend_class_ok(const monthend_class_t *entry) {
    if (entry->person == 0 || entry->reserved != 0 || entry->reserved2 != 0) return false;
    return entry->class <= MONTHEND_CLASSES && eik_ok(entry->eik);
}
