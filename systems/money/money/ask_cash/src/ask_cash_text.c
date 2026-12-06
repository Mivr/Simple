#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

enum { ASK_CASH_LAST_DAY = 84005, ASK_CASH_DAY_SECONDS = 86400 };

void ask_cash_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void ask_cash_put_date(core_buf_t *text, int32_t night) {
    char shown[WORDS_DATE_BYTES];
    core_buf_put(text, shown, words_date_text(night, shown, sizeof shown));
}

void ask_cash_put_cents(core_buf_t *text, int64_t cents) {
    char shown[WORDS_CENTS_BYTES];
    core_buf_put(text, shown, words_cents_text(cents, shown, sizeof shown));
}

void ask_cash_put_local_time(core_buf_t *text, int64_t utc) {
    int64_t last = (int64_t)ASK_CASH_LAST_DAY * ASK_CASH_DAY_SECONDS;
    char shown[WORDS_TIME_BYTES];
    core_buf_put(text, shown, words_time_text(utc > last ? last : utc, ASK_CASH_UTC_OFFSET_S, shown, sizeof shown));
}

void ask_cash_put_late(ask_cash_run *run) {
    core_buf_t line;
    (void)core_buf_init(&line, run->late, sizeof run->late);
    ask_cash_put(&line, "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, ");
    ask_cash_put_date(&line, run->tonight);
    ask_cash_put(&line, ".");
}

void ask_cash_fail_line(const ask_cash_run *run, core_buf_t *line) {
    args_fail(run->reader, core_buf_cstr(line));
}

int32_t ask_cash_listing_night(int32_t night) {
    if (night < MONEY_NIGHT_MIN) return MONEY_NIGHT_MIN;
    return night > MONEY_NIGHT_MAX ? MONEY_NIGHT_MAX : night;
}
