#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { LOG_CAP = 64, FACT_BYTES = 512 };

typedef struct logged_fact {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[FACT_BYTES];
} logged_fact;

static const char fixture_name[] = "Морски Склад ООД, доставка на лед и чаши";
static const char fixture_reference[] = "Order 7781";

static logged_fact facts[LOG_CAP];
static uint32_t logged;
static bankbook_book live;
static bankbook_book replayed;
static bench_record record;

static void keep_outputs(void) {
    for (uint32_t index = 0; index < bankbook_bench_outputs(); index++) {
        if (!bankbook_bench_output_at(index, &record) || logged >= LOG_CAP || record.length > FACT_BYTES) continue;
        if (record.kind == BOOKS_ANSWERED_LINES || record.kind == BOOKS_ANSWERED_BATCH) continue;
        facts[logged].kind = record.kind;
        facts[logged].length = record.length;
        memcpy(facts[logged].bytes, record.bytes, record.length);
        logged++;
    }
}

static void keep_fact(uint16_t kind, const void *payload, uint32_t length) {
    if (logged >= LOG_CAP) return;
    facts[logged].kind = kind;
    facts[logged].length = length;
    memcpy(facts[logged].bytes, payload, length);
    logged++;
}

static void accounts(void) {
    books_set_account main_bank = bench_account("main-bank", BENCH_EUR, bench_day("2026-01-01"));
    books_set_account leva_bank = bench_account("leva-bank", BENCH_BGN, bench_day("2026-02-01"));
    books_set_account closing = bankbook_bench_change(2, BOOKS_ACCOUNT_GIVEN_CLOSED);
    closing.closed_day = bench_day("2026-12-31");
    (void)bench_put_account(&main_bank);
    keep_outputs();
    (void)bench_put_account(&leva_bank);
    keep_outputs();
    (void)bench_put_account(&leva_bank);
    keep_outputs();
    (void)bench_put_account(&closing);
    keep_outputs();
}

static void statements(void) {
    books_submit_statement october = bench_statement(1, bench_day("2026-10-01"), bench_day("2026-10-31"), (bench_balance){500, 900});
    books_submit_statement leva = bench_statement(2, bench_day("2026-10-01"), bench_day("2026-10-15"), (bench_balance){0, 0});
    october.n_lines = 2;
    (void)bench_put_statement(&october);
    keep_outputs();
    (void)bench_put_statement(&october);
    keep_outputs();
    (void)bench_put_statement(&leva);
    keep_outputs();
    october.statement = 1;
    october.file = 14;
    (void)bench_put_statement(&october);
    keep_outputs();
}

static void lines(void) {
    static books_line_put first;
    static books_line_put second;
    static books_line_put leva;
    bench_line(&first, bench_day("2026-10-02"), 1000, 1);
    bench_line(&second, bench_day("2026-10-09"), -600, 2);
    bench_line(&leva, bench_day("2026-10-05"), 300, 3);
    bench_texts(&first, "Bad \xC3 name", fixture_reference, NULL);
    second.seq = 2;
    (void)bench_put_line(1, &first);
    keep_outputs();
    (void)bench_put_line(1, &second);
    keep_outputs();
    (void)bench_put_line(1, &second);
    keep_outputs();
    (void)bench_put_line(2, &leva);
    keep_outputs();
    second.amount_cents = -601;
    (void)bench_put_line(1, &second);
    keep_outputs();
}

static void texts_voids_and_months(void) {
    books_bankbook_text_set text = {.line = 1, .field = BOOKS_TEXT_NAME, .text_bytes = sizeof fixture_name - 1u};
    books_bankbook_voided voided = {.target = 2, .what = BOOKS_VOID_STATEMENT, .reason = BOOKS_VOID_WRONG_IMPORT,
                                    .person = BENCH_PERSON};
    books_monthend_closed closed = {.month_day = bench_day("2026-10-01"), .person = BENCH_PERSON};
    unsigned char text_fact[sizeof text + sizeof fixture_name];
    memcpy(text_fact, &text, sizeof text);
    memcpy(text_fact + sizeof text, fixture_name, text.text_bytes);
    (void)bench_fold_text(1, BOOKS_TEXT_NAME, fixture_name);
    keep_fact(BOOKS_BANKBOOK_TEXT_SET, text_fact, (uint32_t)(sizeof text + text.text_bytes));
    (void)bench_void(BOOKS_VOID_STATEMENT, 2, BOOKS_VOID_WRONG_IMPORT);
    keep_fact(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided);
    (void)bankbook_bench_close_month(closed.month_day);
    keep_fact(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

static void scenario(void) {
    static books_line_put late;
    bench_line(&late, bench_day("2026-10-29"), 200, 8);
    logged = 0;
    accounts();
    statements();
    lines();
    texts_voids_and_months();
    (void)bench_put_line(1, &late);
    keep_outputs();
}

static void replay(unsigned times) {
    bench_record *fact = &record;
    (void)bankbook_bench_open_direct();
    for (uint32_t position = 0; position < logged; position++) {
        unsigned applied = facts[position].kind == BOOKS_BANKBOOK_REJECTED ? 1u : times;
        fact->kind = facts[position].kind;
        fact->length = facts[position].length;
        memcpy(fact->bytes, facts[position].bytes, fact->length);
        for (unsigned time = 0; time < applied; time++) (void)bankbook_bench_fold(fact, true);
    }
}

static void t_the_scenario_logs_one_fact_per_change_or_refusal(ctest_t *test) {
    CHECK(test, bankbook_bench_open_direct());
    scenario();
    CHECK_EQ_U64(test, logged, 15);
    CHECK_EQ_U64(test, bench_book()->n_accounts, 2);
    CHECK_EQ_U64(test, bench_book()->n_statements, 2);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
    CHECK_EQ_U64(test, bench_book()->n_rejected, 3);
    CHECK_EQ_U64(test, bench_book()->n_refused, 0);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 2)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_statement(bench_book(), 1)->file, 14);
    CHECK_EQ_U64(test, bankbook_line_of(bench_book(), 3)->void_reason, BOOKS_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 1, BOOKS_TEXT_NAME).len, strlen(fixture_name));
    CHECK_EQ_U64(test, bankbook_text(bench_book(), 1, BOOKS_TEXT_REFERENCE).len, strlen(fixture_reference));
}

static void t_replaying_the_log_into_a_zero_state_gives_the_same_bytes(ctest_t *test) {
    CHECK(test, bankbook_bench_open_direct());
    scenario();
    memcpy(&live, bench_book(), sizeof live);
    replay(1);
    CHECK(test, memcmp(bench_book(), &live, sizeof live) == 0);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *test) {
    CHECK(test, bankbook_bench_open_direct());
    scenario();
    replay(1);
    memcpy(&replayed, bench_book(), sizeof replayed);
    replay(2);
    CHECK(test, memcmp(bench_book(), &replayed, sizeof replayed) == 0);
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
    CHECK_EQ_U64(test, bench_book()->pool_used, strlen(fixture_name) + strlen(fixture_reference));
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, bankbook_bench_open());
    scenario();
    CHECK_EQ_U64(test, bench_book()->n_lines, 3);
    memcpy(&live, bench_book(), sizeof live);
    CHECK_EQ_U64(test, evtest_kit_refold(bankbook_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(bench_book(), &live, sizeof live) == 0);
    CHECK(test, !evtest_kit_spoiled(bankbook_bench_kit()));
}

CTEST_SUITE("bankbook_replay",
    {"the_scenario_logs_one_fact_per_change_or_refusal", t_the_scenario_logs_one_fact_per_change_or_refusal},
    {"replaying_the_log_into_a_zero_state_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_state_gives_the_same_bytes},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state})
