#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { STRAY_SEQ = 777, MONTH_2100 = 47482 };

static monthcheck_state kept;
static monthcheck_state image;

static void keep_state(void) {
    memcpy(&kept.bank, bench_bank(), sizeof kept.bank);
    memcpy(&kept.months, bench_months(), sizeof kept.months);
    memcpy(&kept.raises, bench_raises(), sizeof kept.raises);
}

static bool state_kept(void) {
    return memcmp(&kept.bank, bench_bank(), sizeof kept.bank) == 0 &&
           memcmp(&kept.months, bench_months(), sizeof kept.months) == 0 &&
           memcmp(&kept.raises, bench_raises(), sizeof kept.raises) == 0;
}

static evtest_rc fold_account(uint8_t account) {
    books_bankbook_account_set fact = {.account = account, .currency = WORLD_EUR, .opened_day = world_day("2026-10-01")};
    return bench_fold(BOOKS_BANKBOOK_ACCOUNT_SET, &fact, sizeof fact);
}

static evtest_rc fold_mark(int32_t month_day, uint8_t subject) {
    books_monthend_marked fact = {.month_day = month_day, .item = BOOKS_ITEM_STATEMENTS, .action = BOOKS_MARK_WAIVE,
                                  .subject = subject, .person = WORLD_PERSON};
    memcpy(fact.note, "Stray", 5);
    return bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact);
}

static bool fold_ledger_strays(void) {
    books_bankbook_statement_set statement = {.statement = MONTHCHECK_STATEMENTS_CAP + 1u, .account = 1};
    books_bankbook_line_set line = {.line = MONTHCHECK_LINES_CAP + 1u, .account = 1};
    books_bankbook_voided voided = {.target = UINT32_MAX, .what = BOOKS_VOID_LINE, .reason = BOOKS_VOID_OTHER};
    books_bankbook_voided statement_void = {.target = 70000, .what = BOOKS_VOID_STATEMENT, .reason = 1};
    bool folded = fold_account(0) == EVTEST_OK && fold_account(MONTHCHECK_ACCOUNTS_CAP + 1u) == EVTEST_OK;
    folded = bench_fold(BOOKS_BANKBOOK_STATEMENT_SET, &statement, sizeof statement) == EVTEST_OK && folded;
    folded = bench_fold(BOOKS_BANKBOOK_LINE_SET, &line, sizeof line) == EVTEST_OK && folded;
    folded = bench_fold(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided) == EVTEST_OK && folded;
    return bench_fold(BOOKS_BANKBOOK_VOIDED, &statement_void, sizeof statement_void) == EVTEST_OK && folded;
}

static bool fold_month_strays(void) {
    books_monthend_closed closed = {.month_day = MONTH_2100, .person = WORLD_PERSON};
    books_monthend_reopened reopened = {.month_day = 10592, .person = WORLD_PERSON};
    bool folded = fold_mark(world_day("2026-11-01"), 3) == EVTEST_OK;
    memcpy(reopened.note, "Stray", 5);
    folded = bench_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed) == EVTEST_OK && folded;
    return bench_fold(BOOKS_MONTHEND_REOPENED, &reopened, sizeof reopened) == EVTEST_OK && folded;
}

static bool fold_raise_strays(void) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    books_raise_refused refused = {.kind = BOOKS_NOTIFY_STATEMENT_MISSING};
    bool folded;
    bench_numbered_subject(subject, MONTHCHECK_ACCOUNTS_CAP + 1u, "2026-11-01");
    folded = bench_fold_raise(BOOKS_NOTIFY_STATEMENT_MISSING, subject) == EVTEST_OK;
    bench_month_subject(subject, "1999-12-01", 0);
    folded = bench_opened(BOOKS_NOTIFY_MONTH_OPEN, subject) == EVTEST_OK && folded;
    folded = bench_rejected(BOOKS_NOTIFY_UNMATCHED, subject) == EVTEST_OK && folded;
    return bench_fold(BOOKS_RAISE_REFUSED, &refused, sizeof refused) == EVTEST_OK && folded;
}

static void full_image(void) {
    memset(&image, 0, sizeof image);
    image.bank.n_accounts = MONTHCHECK_ACCOUNTS_CAP;
    image.bank.n_statements = MONTHCHECK_STATEMENTS_CAP;
    image.bank.n_lines = MONTHCHECK_LINES_CAP;
    image.months.n_marks = MONTHCHECK_MARKS_CAP;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, bench_open());
    full_image();
    CHECK_EQ_I64(test, bench_preset("books.monthcheck_bank", &image.bank, sizeof image.bank), EVTEST_OK);
    CHECK_EQ_I64(test, bench_preset("books.monthcheck_months", &image.months, sizeof image.months), EVTEST_OK);
    keep_state();
    CHECK(test, fold_ledger_strays() && fold_month_strays() && fold_raise_strays());
    CHECK_EQ_U64(test, bench_bank()->n_rejected, 4);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 3);
    CHECK_EQ_U64(test, bench_raises()->n_ignored, 4);
    kept.bank.n_rejected = 4;
    kept.months.n_rejected = 3;
    kept.raises.n_ignored = 4;
    CHECK(test, state_kept());
}

static void t_a_stored_count_past_the_cap_keeps_the_walk_inside(ctest_t *test) {
    monthcheck_list list;
    CHECK(test, bench_open());
    full_image();
    image.bank.n_accounts = UINT32_MAX;
    image.bank.n_statements = UINT32_MAX;
    image.bank.n_lines = UINT32_MAX;
    image.months.n_marks = UINT32_MAX;
    CHECK_EQ_I64(test, bench_preset("books.monthcheck_bank", &image.bank, sizeof image.bank), EVTEST_OK);
    CHECK_EQ_I64(test, bench_preset("books.monthcheck_months", &image.months, sizeof image.months), EVTEST_OK);
    CHECK_EQ_I64(test, bench_tick(bench_at("2026-12-03")), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    world_reset();
    memcpy(&world_now()->mine.bank, &image.bank, sizeof image.bank);
    memcpy(&world_now()->mine.months, &image.months, sizeof image.months);
    CHECK(test, world_check("2026-11-01", "2026-12-09", &list));
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_STATEMENTS - 1u].state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_STATEMENTS - 1u].subject, 1);
}

static void t_a_stored_pending_of_a_bad_pair_answers_no_refusal(ctest_t *test) {
    CHECK(test, bench_open());
    memset(&image.raises, 0, sizeof image.raises);
    image.raises.pending[3] = (monthcheck_pending){.seq = STRAY_SEQ, .kind = BOOKS_NOTIFY_UNMATCHED, .used = 1};
    image.raises.pending[4] = (monthcheck_pending){.seq = STRAY_SEQ + 1u, .kind = 0x0D01, .used = 1};
    image.raises.pending[5] = (monthcheck_pending){.seq = STRAY_SEQ + 2u, .kind = BOOKS_NOTIFY_FISCAL_MISSING,
                                                   .used = 0};
    CHECK_EQ_I64(test, bench_preset("books.monthcheck_raises", &image.raises, sizeof image.raises), EVTEST_OK);
    for (uint64_t seq = STRAY_SEQ; seq <= STRAY_SEQ + 2u; seq++) {
        CHECK_EQ_I64(test, bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
        CHECK_EQ_U64(test, bench_outputs(), 0);
    }
}

static bool fold_life(void) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    books_bankbook_statement_set statement = {.statement = 1, .account = 1, .from_day = world_day("2026-10-01"),
                                              .to_day = world_day("2026-11-30"), .file = 4, .n_lines = 1,
                                              .closing_cents = -300};
    books_bankbook_line_set line = {.line = 1, .account = 1, .statement = 1, .booked_day = world_day("2026-11-10"),
                                    .amount_cents = -300};
    books_bankbook_voided voided = {.target = 1, .what = BOOKS_VOID_LINE, .reason = BOOKS_VOID_DUPLICATE};
    bool folded = fold_account(1) == EVTEST_OK && fold_mark(world_day("2026-11-01"), 1) == EVTEST_OK;
    folded = bench_fold(BOOKS_BANKBOOK_STATEMENT_SET, &statement, sizeof statement) == EVTEST_OK && folded;
    folded = bench_fold(BOOKS_BANKBOOK_LINE_SET, &line, sizeof line) == EVTEST_OK && folded;
    folded = bench_fold(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided) == EVTEST_OK && folded;
    bench_month_subject(subject, "2026-11-01", 0);
    folded = bench_tick(bench_at("2026-12-11")) == EVTEST_OK && folded;
    folded = bench_opened(BOOKS_NOTIFY_UNMATCHED, subject) == EVTEST_OK && folded;
    folded = bench_tick(bench_at("2026-12-11") + 60) == EVTEST_OK && folded;
    return bench_rejected(BOOKS_NOTIFY_MONTH_OPEN, subject) == EVTEST_OK && folded;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    books_monthend_closed closed = {.month_day = world_day("2026-10-01"), .person = WORLD_PERSON};
    CHECK(test, bench_open());
    CHECK(test, fold_life());
    CHECK_EQ_I64(test, bench_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed), EVTEST_OK);
    CHECK(test, bench_months()->months[321].state == MONTHCHECK_MONTH_CLOSED);
    CHECK_EQ_U64(test, bench_bank()->lines[0].void_reason, BOOKS_VOID_DUPLICATE);
    keep_state();
    CHECK_EQ_I64(test, evtest_kit_refold(bench_kit()), EVTEST_OK);
    CHECK(test, state_kept());
    CHECK_EQ_U64(test, bench_months()->n_marks, 1);
}

CTEST_SUITE("monthcheck_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"a_stored_count_past_the_cap_keeps_the_walk_inside", t_a_stored_count_past_the_cap_keeps_the_walk_inside},
            {"a_stored_pending_of_a_bad_pair_answers_no_refusal", t_a_stored_pending_of_a_bad_pair_answers_no_refusal},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
