#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

enum { SECONDS_DAY = 86400, DAYS_WEEK = 7 };

static const char *const view_cash_books_weekdays[DAYS_WEEK] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

int64_t view_cash_books_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)VIEW_CASH_BOOKS_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void view_cash_books_put_weekday(rows *builder, int32_t night) {
    rows_literal(builder, view_cash_books_weekdays[((night % DAYS_WEEK) + DAYS_WEEK) % DAYS_WEEK]);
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

void view_cash_books_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset, const words_noun *noun) {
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
