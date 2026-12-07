#include "tools/loggen/src/loggen_internal.h"

enum { LINES_A_DAY = 3, STATEMENT_ACCOUNT_BASE = 0, MONTH_NOW = 684, CLOSE_FIRST_DAY = 2, CLOSE_EVERY = 10, SUGGEST_EVERY = 7 };

static void put_line(loggen_t *gen, uint32_t place, uint64_t night) {
    gen->counts.lines++;
    if (place > 0) {
        loggen_put(gen, ",");
    }
    loggen_text(gen, "{\"booked_date\":\"<date:a>\",\"amount\":-<euro:b>,\"bank_ref\":\"b<c>\",\"seq\":",
                loggen_with(night, gen->counts.lines, gen->counts.lines));
    loggen_put_u64(gen, place + 1u);
    loggen_put(gen, "}");
}

static void statement_with_lines(loggen_t *gen, uint64_t night) {
    gen->counts.statements++;
    loggen_call(gen, LOGGEN_CALL_BOOKS_STATEMENT, loggen_with(STATEMENT_ACCOUNT_BASE, night, LINES_A_DAY));
    loggen_call_head(gen, LOGGEN_CALL_BOOKS_LINES, loggen_with(STATEMENT_ACCOUNT_BASE, gen->counts.statements, 0));
    for (uint32_t place = 0; place < LINES_A_DAY; place++) {
        put_line(gen, place, night);
    }
    loggen_put(gen, "]}\n");
}

static void match_cycle(loggen_t *gen, uint32_t day) {
    loggen_call(gen, LOGGEN_CALL_BOOKS_MATCH_FULL, loggen_with(gen->counts.lines - 2u, 0, 0));
    gen->counts.matches++;
    if (day % 3u == 2u) {
        loggen_call(gen, LOGGEN_CALL_BOOKS_UNMATCH, loggen_with(gen->counts.matches, 0, 0));
    }
    if (day % 5u == 4u) {
        loggen_call(gen, LOGGEN_CALL_BOOKS_VOID, loggen_with(gen->counts.lines, 0, 0));
    }
    if (day % SUGGEST_EVERY == 0) {
        loggen_call(gen, LOGGEN_CALL_BOOKS_SUGGESTIONS, loggen_with(MONTH_NOW + day / 30u, 0, 0));
    }
}

void loggen_unit_books(loggen_t *gen, uint32_t day) {
    uint64_t night = LOGGEN_START_NIGHT + day;
    if (day == 0) {
        loggen_call(gen, LOGGEN_CALL_BOOKS_ACCOUNT, loggen_with(STATEMENT_ACCOUNT_BASE, 0, 0));
    }
    statement_with_lines(gen, night);
    match_cycle(gen, day);
}

static void close_month(loggen_t *gen, uint64_t month) {
    for (uint32_t item = 0; item < 6u; item++) {
        loggen_call(gen, LOGGEN_CALL_MONTH_WAIVE, loggen_with(month, item, 0));
    }
    loggen_call(gen, LOGGEN_CALL_MONTH_CONFIRM, loggen_with(month, 0, 0));
    loggen_call(gen, LOGGEN_CALL_MONTH_CONFIRM, loggen_with(month, 1, 0));
    loggen_call(gen, LOGGEN_CALL_MONTH_CLOSE, loggen_with(month, 0, 0));
}

static void month_cycle(loggen_t *gen, uint32_t day) {
    uint64_t month = MONTH_NOW - 1u - day / CLOSE_EVERY;
    if (day % CLOSE_EVERY == CLOSE_FIRST_DAY) {
        close_month(gen, month);
    } else if (day % CLOSE_EVERY == 5u) {
        loggen_call(gen, LOGGEN_CALL_MONTH_CONFIRM, loggen_with(month, 2, 0));
    } else if (day % CLOSE_EVERY == 7u) {
        loggen_call(gen, LOGGEN_CALL_MONTH_REOPEN, loggen_with(month, 0, 0));
    }
}

void loggen_unit_monthend(loggen_t *gen, uint32_t day) {
    if (day == 0) {
        loggen_call(gen, LOGGEN_CALL_MONTH_DEVICE, loggen_with(0, 0, 0));
    }
    loggen_call(gen, LOGGEN_CALL_MONTH_CLASS, loggen_with(day, 0, 0));
    if (day % 7u == 1u) {
        loggen_call(gen, (day / 7u) % 2u == 0 ? LOGGEN_CALL_MONTH_REPORT_PAYMENTS : LOGGEN_CALL_MONTH_REPORT_VAT,
                    loggen_with(0, MONTH_NOW - 1u - day / 7u, day));
    }
    month_cycle(gen, day);
}
