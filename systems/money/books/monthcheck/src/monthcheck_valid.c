#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { ASCII_SPACE = 0x20, ASCII_DELETE = 0x7F };

static size_t text_length(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != '\0') length++;
    return length;
}

static bool zero_after(const char *text, size_t from, size_t capacity) {
    for (size_t position = from; position < capacity; position++) {
        if (text[position] != '\0') return false;
    }
    return true;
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

bool monthcheck_text_valid(const char *text, size_t capacity, size_t least, size_t most) {
    size_t length = text_length(text, capacity);
    if (length < least || length > most) return false;
    return zero_after(text, length, capacity) && printable_utf8(text, length);
}

bool monthcheck_month_valid(int32_t month_day, int64_t decided_s) {
    int32_t decided_month = eutime_month_first(eutime_local_day(decided_s, MONTHCHECK_UTC_OFFSET_S));
    if (!monthcheck_month_first(month_day)) return false;
    return decided_month != 0 && month_day <= decided_month;
}

static bool action_fits_item(uint8_t action, uint8_t item) {
    if (item < BOOKS_ITEM_STATEMENTS || item > MONTHCHECK_ITEMS) return false;
    if (action == BOOKS_MARK_CONFIRM) return item >= BOOKS_ITEM_PAPER_INVOICES_SCANNED;
    if (action == BOOKS_MARK_WAIVE) return item <= BOOKS_ITEM_SHIFTS;
    return action == BOOKS_MARK_WITHDRAW;
}

static uint8_t subject_most(uint8_t item) {
    if (item == BOOKS_ITEM_STATEMENTS) return BOOKS_ACCOUNTS_MAX;
    if (item == BOOKS_ITEM_FISCAL) return BOOKS_DEVICES_MAX;
    return 0;
}

static bool subject_valid(const books_monthend_marked *event) {
    if (event->subject == 0) return event->report == BOOKS_REPORT_BOTH;
    if (event->action == BOOKS_MARK_CONFIRM || event->subject > subject_most(event->item)) return false;
    if (event->report == BOOKS_REPORT_BOTH) return true;
    return event->item == BOOKS_ITEM_FISCAL && event->report <= BOOKS_REPORT_VAT;
}

static bool note_valid(const books_monthend_marked *event) {
    size_t least = event->action == BOOKS_MARK_WAIVE ? 1u : 0u;
    size_t most = event->action == BOOKS_MARK_WITHDRAW ? 0u : (size_t)BOOKS_MARK_NOTE_MAX;
    return monthcheck_text_valid(event->note, sizeof event->note, least, most);
}

bool monthcheck_mark_valid(const books_monthend_marked *event, int64_t decided_s) {
    if (event->person == 0 || decided_s <= 0 || event->reserved2 != 0) return false;
    if (!action_fits_item(event->action, event->item) || !subject_valid(event) || !note_valid(event)) return false;
    return monthcheck_month_valid(event->month_day, decided_s);
}
