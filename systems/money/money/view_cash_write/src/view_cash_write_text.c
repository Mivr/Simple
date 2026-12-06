#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

enum { WEEK_DAYS = 7 };

static const char *const view_cash_write_days[WEEK_DAYS] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

uint64_t view_cash_write_magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

int64_t view_cash_write_saturating_add(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

void view_cash_write_put_weekday(rows *builder, int32_t night) {
    int32_t index = ((night % WEEK_DAYS) + WEEK_DAYS) % WEEK_DAYS;
    rows_literal(builder, view_cash_write_days[index]);
}

int64_t view_cash_write_clamped_utc(int64_t utc) {
    const int64_t last = (int64_t)VIEW_CASH_WRITE_NIGHT_MAX * VIEW_CASH_WRITE_DAY_SECONDS;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void view_cash_write_put_person(rows *builder, const view_cash_write_subject *subject, uint32_t person) {
    core_str_t name = money_venue_person_name(subject->venue, person);
    if (name.len > 0u) {
        rows_text(builder, VIEW_CASH_WRITE_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, person);
}

void view_cash_write_put_verdict(rows *builder, int64_t difference) {
    uint64_t size = view_cash_write_magnitude(difference);
    if (size == 0u) {
        rows_literal(builder, "exact");
    } else if (size <= VIEW_CASH_WRITE_TILL_CHANGE_CENTS) {
        rows_literal(builder, "within 10.00: till change");
    } else if (size <= VIEW_CASH_WRITE_RECHECK_CENTS) {
        rows_literal(builder, "10.00 to 50.00: recheck the payouts and storno receipts");
    } else {
        rows_literal(builder, "over 50.00: a real gap, walk the cash path");
    }
}

void view_cash_write_put_direction(rows *builder, uint8_t direction) {
    rows_literal(builder, direction == LEDGER_SHARED_OUT ? "out" : "in");
}

void view_cash_write_put_reference(rows *builder, const char *label, uint32_t identifier) {
    if (identifier == 0u) return;
    rows_literal(builder, label);
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, identifier);
}

void view_cash_write_put_other(rows *builder, const char *what, uint8_t reason) {
    rows_literal(builder, "Refused: the ");
    rows_literal(builder, what);
    rows_literal(builder, " is not valid (reason ");
    rows_unsigned(builder, VIEW_CASH_WRITE_KEY_NUMBER, reason);
    rows_literal(builder, "); nothing changed.\n");
}

void view_cash_write_put_texts_full(rows *builder, const char *advice) {
    rows_literal(builder, "Refused: the cash ledger's text space is full; ");
    rows_literal(builder, advice);
    rows_literal(builder, " Nothing changed.\n");
}
