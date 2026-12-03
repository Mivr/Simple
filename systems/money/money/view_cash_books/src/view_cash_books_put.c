#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

enum { SECONDS_DAY = 86400, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60, DAYS_WEEK = 7, CLOCK_BYTES = 6 };

static const char *const view_cash_books_weekdays[DAYS_WEEK] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

static int32_t view_cash_books_clamped_day(int64_t day) {
    if (day < 0) return 0;
    return day > VIEW_CASH_BOOKS_LAST_DAY ? VIEW_CASH_BOOKS_LAST_DAY : (int32_t)day;
}

static int64_t view_cash_books_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)VIEW_CASH_BOOKS_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

static void view_cash_books_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void view_cash_books_put_date(rows *builder, int32_t night) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(view_cash_books_clamped_day(night), shown, sizeof shown);
    rows_text(builder, VIEW_CASH_BOOKS_KEY_DATE, (core_str_t){shown, length});
}

void view_cash_books_put_weekday(rows *builder, int32_t night) {
    rows_literal(builder, view_cash_books_weekdays[((night % DAYS_WEEK) + DAYS_WEEK) % DAYS_WEEK]);
}

void view_cash_books_put_time(rows *builder, int64_t utc) {
    char shown[EUTIME_DAY_TEXT_BYTES + CLOCK_BYTES];
    int64_t moment = view_cash_books_clamped_moment(utc);
    int32_t day = eutime_local_day(moment, VIEW_CASH_BOOKS_UTC_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, VIEW_CASH_BOOKS_UTC_OFFSET_S) - (int64_t)day * SECONDS_DAY;
    size_t length = eutime_day_to_text(view_cash_books_clamped_day(day), shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    view_cash_books_two_digits(shown + length + 1, second / SECONDS_HOUR);
    shown[length + 3] = ':';
    view_cash_books_two_digits(shown + length + 4, second % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, VIEW_CASH_BOOKS_KEY_TIME, (core_str_t){shown, length + CLOCK_BYTES});
}

void view_cash_books_put_person(rows *builder, const money_venue_venue *venue, uint32_t person) {
    core_str_t name = money_venue_person_name(venue, person);
    if (name.len > 0) {
        rows_text(builder, VIEW_CASH_BOOKS_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_PERSON, person);
}

void view_cash_books_put_verdict(rows *builder, int64_t difference) {
    uint64_t size = difference < 0 ? (uint64_t)0 - (uint64_t)difference : (uint64_t)difference;
    if (size == 0) {
        rows_literal(builder, "exact");
    } else if (size <= VIEW_CASH_BOOKS_TILL_CHANGE_CENTS) {
        rows_literal(builder, "within 10.00: till change");
    } else if (size <= VIEW_CASH_BOOKS_RECHECK_CENTS) {
        rows_literal(builder, "10.00 to 50.00: recheck the payouts and storno receipts");
    } else {
        rows_literal(builder, "over 50.00: a real gap, walk the cash path");
    }
}

void view_cash_books_put_direction(rows *builder, uint8_t direction) {
    rows_literal(builder, direction == LEDGER_SHARED_OUT ? "out" : "in");
}

void view_cash_books_put_signed(rows *builder, uint8_t key, int64_t cents) {
    if (cents >= 0) rows_literal(builder, "+");
    rows_cents(builder, key, cents);
}

void view_cash_books_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_cash_books_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset, const view_cash_books_noun *noun) {
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_NUMBER, not_shown);
    rows_literal(builder, " more ");
    rows_literal(builder, not_shown == 1u ? noun->one : noun->many);
    rows_literal(builder, " not shown; call again with offset ");
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_OFFSET, next_offset);
    rows_literal(builder, " to see them.\n");
}

void view_cash_books_put_reference(rows *builder, const char *label, uint32_t number) {
    if (number == 0) return;
    rows_literal(builder, label);
    rows_unsigned(builder, VIEW_CASH_BOOKS_KEY_ID, number);
}

void view_cash_books_put_note(rows *builder, const view_cash_books_note *note) {
    if (note->missing) {
        rows_literal(builder, " | note incomplete");
        return;
    }
    if (!note->complete) return;
    rows_literal(builder, " | note: ");
    rows_text(builder, VIEW_CASH_BOOKS_KEY_NOTE, note->text);
}

uint32_t view_cash_books_budget_left(uint32_t closing_bytes) {
    uint32_t reserved = VIEW_CASH_BOOKS_NOT_SHOWN_RESERVE + closing_bytes;
    return reserved >= VIEW_CASH_BOOKS_TEXT_BUDGET ? 0 : VIEW_CASH_BOOKS_TEXT_BUDGET - reserved;
}
