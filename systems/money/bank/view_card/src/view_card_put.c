#include <stdint.h>
#include <string.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

enum { SECONDS_DAY = 86400, DAYS_WEEK = 7, WEEKDAY_SHORT = 3 };

static const char *const view_card_weekdays[DAYS_WEEK] = {"Thursday", "Friday",  "Saturday", "Sunday",
                                                          "Monday",   "Tuesday", "Wednesday"};

int64_t view_card_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)VIEW_CARD_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void view_card_put_weekday(rows *builder, int32_t night, bool full_name) {
    const char *name = view_card_weekdays[((night % DAYS_WEEK) + DAYS_WEEK) % DAYS_WEEK];
    rows_text(builder, VIEW_CARD_KEY_WEEKDAY, (core_str_t){name, full_name ? strlen(name) : WEEKDAY_SHORT});
}

void view_card_put_night(rows *builder, int32_t night) {
    words_put_date(builder, VIEW_CARD_KEY_DATE, night);
    rows_literal(builder, " (");
    view_card_put_weekday(builder, night, true);
    rows_literal(builder, ")");
}

void view_card_put_money(rows *builder, int64_t cents, uint16_t currency) {
    rows_cents(builder, VIEW_CARD_KEY_AMOUNT, cents);
    if (currency == VIEW_CARD_CURRENCY_EUR) rows_literal(builder, " EUR");
}

void view_card_put_signed_money(rows *builder, int64_t cents, uint16_t currency) {
    if (cents >= 0) rows_literal(builder, "+");
    view_card_put_money(builder, cents, currency);
}

void view_card_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, VIEW_CARD_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}

uint32_t view_card_limit(uint32_t start) {
    return start + VIEW_CARD_TEXT_BUDGET - VIEW_CARD_NOT_SHOWN_RESERVE;
}
