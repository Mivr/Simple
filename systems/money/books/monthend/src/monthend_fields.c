#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/argcode/argcode.h"
#include "systems/money/books/monthend/src/monthend_glue.h"

enum { ASCII_SPACE = 0x20, ASCII_DELETE = 0x7F, EIK_SHORT = 9, EIK_LONG = 13 };

int64_t monthend_seconds(const ev_head *head) {
    if (!ev_time_known(head)) return 0;
    return head->time_us / MONTHEND_US_PER_SECOND;
}

bool monthend_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

size_t monthend_text_length(const char *text, size_t capacity) {
    size_t length = 0;
    while (length < capacity && text[length] != '\0') length++;
    return length;
}

bool monthend_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t position = 0; position < count; position++) {
        if (byte[position] != 0u) return false;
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
        if (step == 0u) return false;
        position += step;
    }
    return true;
}

static bool text_valid(const char *text, size_t capacity, size_t least, size_t most) {
    size_t length = monthend_text_length(text, capacity);
    if (length < least || length > most) return false;
    if (!monthend_all_zero(text + length, capacity - length)) return false;
    return printable_utf8(text, length);
}

static bool month_valid(int32_t month_day, int64_t seconds) {
    int32_t decided_month = eutime_month_first(eutime_local_day(seconds, MONTHEND_UTC_OFFSET_S));
    if (month_day < BOOKS_DAY_MIN || month_day > BOOKS_DAY_MAX) return false;
    if (eutime_month_first(month_day) != month_day) return false;
    return decided_month != 0 && month_day <= decided_month;
}

static bool action_fits_item(uint8_t action, uint8_t item) {
    if (item < BOOKS_ITEM_STATEMENTS || item > MONTHEND_ITEMS) return false;
    if (action == BOOKS_MARK_CONFIRM) return item >= BOOKS_ITEM_PAPER_INVOICES_SCANNED;
    if (action == BOOKS_MARK_WAIVE) return item <= BOOKS_ITEM_SHIFTS;
    return action == BOOKS_MARK_WITHDRAW;
}

static uint8_t subject_most(uint8_t item) {
    if (item == BOOKS_ITEM_STATEMENTS) return MONTHEND_ACCOUNT_SUBJECT_MAX;
    if (item == BOOKS_ITEM_FISCAL) return MONTHEND_DEVICE_SUBJECT_MAX;
    return 0;
}

static bool subject_valid(const books_monthend_marked *mark) {
    if (mark->subject == 0u) return mark->report == BOOKS_REPORT_BOTH;
    if (mark->action == BOOKS_MARK_CONFIRM || mark->subject > subject_most(mark->item)) return false;
    if (mark->report == BOOKS_REPORT_BOTH) return true;
    return mark->item == BOOKS_ITEM_FISCAL && mark->report <= BOOKS_REPORT_VAT;
}

static bool mark_note_valid(const books_monthend_marked *mark) {
    size_t least = mark->action == BOOKS_MARK_WAIVE ? 1u : 0u;
    size_t most = mark->action == BOOKS_MARK_WITHDRAW ? 0u : (size_t)MONTHEND_NOTE_BYTES;
    return text_valid(mark->note, sizeof mark->note, least, most);
}

static bool mark_fields_valid(const books_monthend_marked *mark, int64_t seconds) {
    if (mark->person == 0u || seconds <= 0 || mark->reserved2 != 0u) return false;
    return action_fits_item(mark->action, mark->item) && subject_valid(mark) && mark_note_valid(mark);
}

uint8_t monthend_mark_problem(const books_monthend_marked *mark, int64_t seconds) {
    if (!mark_fields_valid(mark, seconds)) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (!month_valid(mark->month_day, seconds)) return BOOKS_MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_EMIT;
}

uint8_t monthend_close_problem(const books_monthend_closed *closing, int64_t seconds) {
    if (closing->person == 0u || seconds <= 0) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (!month_valid(closing->month_day, seconds)) return BOOKS_MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_EMIT;
}

bool monthend_close_in_time(int32_t month_day, int64_t seconds) {
    int32_t first_allowed = eutime_month_next(month_day) + (MONTHEND_CLOSE_FROM_DAY - 1);
    return eutime_local_day(seconds, MONTHEND_UTC_OFFSET_S) >= first_allowed;
}

uint8_t monthend_reopen_problem(const books_monthend_reopened *reopen, int64_t seconds) {
    if (reopen->person == 0u || seconds <= 0) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (!text_valid(reopen->note, sizeof reopen->note, 1u, sizeof reopen->note)) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (!month_valid(reopen->month_day, seconds)) return BOOKS_MONTHEND_REJECT_BAD_MONTH;
    return MONTHEND_EMIT;
}

static bool eik_valid(const char *eik) {
    size_t length = monthend_text_length(eik, MONTHEND_EIK_BYTES);
    core_str_t text = {eik, length};
    if (length != EIK_SHORT && length != EIK_LONG) return false;
    if (!monthend_all_zero(eik + length, MONTHEND_EIK_BYTES - length)) return false;
    return argcode_eik_valid(text);
}

bool monthend_class_valid(const books_monthend_class_set *entry) {
    if (entry->person == 0u || entry->reserved != 0u || entry->reserved2 != 0u) return false;
    return entry->supplier_class <= MONTHEND_CLASSES && eik_valid(entry->eik);
}
