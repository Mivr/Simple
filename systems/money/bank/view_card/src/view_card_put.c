#include <stdint.h>
#include <string.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

_Static_assert(VIEW_CARD_KEY_NUMBER == BANK_LINES_KEY_NUMBER && VIEW_CARD_KEY_OFFSET == BANK_LINES_KEY_OFFSET &&
                   VIEW_CARD_KEY_ID == BANK_LINES_KEY_ID,
               "the keys of the shared helper are the view's");
_Static_assert(VIEW_CARD_TEXT_BUDGET == BANK_LINES_TEXT_BUDGET && VIEW_CARD_NOT_SHOWN_RESERVE == BANK_LINES_NOT_SHOWN_RESERVE &&
                   VIEW_CARD_LAST_DAY == BANK_LINES_LAST_DAY && VIEW_CARD_UTC_OFFSET_S == BANK_LINES_UTC_OFFSET_S,
               "the limits of the shared helper are the view's");

enum { SECONDS_DAY = 86400, DAYS_WEEK = 7, WEEKDAY_SHORT = 3 };

static const char *const view_card_weekdays[DAYS_WEEK] = {"Thursday", "Friday",  "Saturday", "Sunday",
                                                          "Monday",   "Tuesday", "Wednesday"};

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
