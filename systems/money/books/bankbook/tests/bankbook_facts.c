#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { OCTOBER_OPENING = 100000, OCTOBER_FILE = 7, OCTOBER_LINES = 3 };

static bench_record fact_record;

static bool bench_fold_fact(uint16_t kind, const void *payload, uint32_t length) {
    fact_record.kind = kind;
    fact_record.length = length;
    memcpy(fact_record.bytes, payload, length);
    return bankbook_bench_fold(&fact_record, true) == EVTEST_OK;
}

bool bankbook_bench_close_month(int32_t month_first) {
    books_monthend_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.month_day = month_first;
    closed.person = BENCH_PERSON;
    return bench_fold_fact(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

bool bench_reopen_month(int32_t month_first) {
    books_monthend_reopened reopened;
    memset(&reopened, 0, sizeof reopened);
    reopened.month_day = month_first;
    reopened.person = BENCH_PERSON;
    memcpy(reopened.note, "Late fee", strlen("Late fee"));
    return bench_fold_fact(BOOKS_MONTHEND_REOPENED, &reopened, sizeof reopened);
}

uint8_t bench_void(uint8_t what, uint32_t target, uint8_t reason) {
    bankbook_voiding voiding = {.target = target, .what = what, .reason = reason, .person = BENCH_PERSON};
    books_bankbook_voided voided = {.target = target, .what = what, .reason = reason, .person = BENCH_PERSON};
    uint8_t problem = bankbook_void_problem(bench_book(), &voiding);
    if (problem != BANKBOOK_VALID) return problem;
    return bench_fold_fact(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided) ? BENCH_ACCEPTED : BENCH_ODD;
}

bool bench_fold_text(uint32_t line, uint8_t field, const char *text) {
    books_bankbook_text_set made = {.line = line, .field = field, .text_bytes = (uint16_t)strlen(text)};
    fact_record.kind = BOOKS_BANKBOOK_TEXT_SET;
    fact_record.length = (uint32_t)(sizeof made + made.text_bytes);
    memcpy(fact_record.bytes, &made, sizeof made);
    memcpy(fact_record.bytes + sizeof made, text, made.text_bytes);
    return bankbook_bench_fold(&fact_record, true) == EVTEST_OK;
}

bool bench_fold_line(const books_bankbook_line_set *line, const char *texts) {
    size_t length = texts == NULL ? 0u : strlen(texts);
    fact_record.kind = BOOKS_BANKBOOK_LINE_SET;
    fact_record.length = (uint32_t)(sizeof *line + length);
    memcpy(fact_record.bytes, line, sizeof *line);
    if (length > 0u) memcpy(fact_record.bytes + sizeof *line, texts, length);
    return bankbook_bench_fold(&fact_record, true) == EVTEST_OK;
}

static bool october_lines(void) {
    static books_line_put lines[OCTOBER_LINES];
    bench_line(&lines[0], bench_day("2026-10-03"), 25000, 1);
    bench_line(&lines[1], bench_day("2026-10-10"), -4000, 2);
    bench_line(&lines[2], bench_day("2026-10-20"), 1500, 3);
    lines[1].seq = 2;
    lines[2].seq = 3;
    return bench_put_lines(1, lines, OCTOBER_LINES) == BOOKS_OUTCOME_DONE && bench_book()->n_lines == OCTOBER_LINES;
}

bool bench_october(void) {
    books_set_account main_bank = bench_account("main-bank", BENCH_EUR, bench_day("2026-01-01"));
    books_set_account leva_bank = bench_account("leva-bank", BENCH_BGN, bench_day("2026-01-01"));
    books_submit_statement statement =
        bench_statement(1, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){OCTOBER_OPENING, OCTOBER_OPENING + 22500});
    statement.n_lines = OCTOBER_LINES;
    statement.file = OCTOBER_FILE;
    if (bench_put_account(&main_bank) != BENCH_ACCEPTED) return false;
    if (bench_put_account(&leva_bank) != BENCH_ACCEPTED) return false;
    if (bench_put_statement(&statement) != BENCH_ACCEPTED) return false;
    return october_lines();
}
