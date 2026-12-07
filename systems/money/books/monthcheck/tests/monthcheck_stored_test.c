#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { STRAY_SEQ = 777 };

static monthcheck_raises kept_raises;
static monthcheck_raises raises_image;
static bankbook_book kept_bank;
static bankbook_book bank_image;
static monthend_months kept_months;
static monthend_months months_image;

static void keep_state(void) {
    memcpy(&kept_bank, monthcheck_bench_bank(), sizeof kept_bank);
    memcpy(&kept_months, monthcheck_bench_months(), sizeof kept_months);
    memcpy(&kept_raises, monthcheck_bench_raises(), sizeof kept_raises);
}

static bool state_kept(void) {
    return memcmp(&kept_bank, monthcheck_bench_bank(), sizeof kept_bank) == 0 &&
           memcmp(&kept_months, monthcheck_bench_months(), sizeof kept_months) == 0 &&
           memcmp(&kept_raises, monthcheck_bench_raises(), sizeof kept_raises) == 0;
}

static evtest_rc fold_account(uint8_t account) {
    books_bankbook_account_set fact = {.account = account, .currency = WORLD_EUR, .opened_day = world_day("2026-10-01")};
    return monthcheck_bench_fold(BOOKS_BANKBOOK_ACCOUNT_SET, &fact, sizeof fact);
}

static evtest_rc fold_mark(int32_t month_day, uint8_t subject) {
    books_monthend_marked fact = {.month_day = month_day, .item = BOOKS_ITEM_STATEMENTS, .action = BOOKS_MARK_WAIVE,
                                  .subject = subject, .person = WORLD_PERSON};
    memcpy(fact.note, "Stray", 5);
    return monthcheck_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact);
}

static bool fold_raise_strays(void) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    books_raise_refused refused = {.kind = BOOKS_NOTIFY_STATEMENT_MISSING};
    bool folded;
    bench_numbered_subject(subject, BOOKS_ACCOUNTS_MAX + 1u, "2026-11-01");
    folded = monthcheck_bench_fold_raise(BOOKS_NOTIFY_STATEMENT_MISSING, subject) == EVTEST_OK;
    bench_month_subject(subject, "1999-12-01", 0);
    folded = monthcheck_bench_opened(BOOKS_NOTIFY_MONTH_OPEN, subject) == EVTEST_OK && folded;
    folded = monthcheck_bench_rejected(BOOKS_NOTIFY_UNMATCHED, subject) == EVTEST_OK && folded;
    return monthcheck_bench_fold(BOOKS_RAISE_REFUSED, &refused, sizeof refused) == EVTEST_OK && folded;
}

static void full_raises(void) {
    memset(&raises_image, 0, sizeof raises_image);
    memset(raises_image.raised, 0xFF, sizeof raises_image.raised);
    for (uint32_t slot = 0; slot < MONTHCHECK_PENDING_CAP; slot++) {
        raises_image.pending[slot] = (monthcheck_pending){.seq = STRAY_SEQ + slot, .kind = BOOKS_NOTIFY_UNMATCHED,
                                                          .used = 1};
    }
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, monthcheck_bench_open());
    full_raises();
    CHECK_EQ_I64(test, monthcheck_bench_preset("books.monthcheck_raises", &raises_image, sizeof raises_image), EVTEST_OK);
    keep_state();
    CHECK(test, fold_raise_strays());
    CHECK_EQ_U64(test, monthcheck_bench_raises()->n_ignored, 4);
    kept_raises.n_ignored = 4;
    CHECK(test, state_kept());
}

static void huge_counts(void) {
    memset(&bank_image, 0, sizeof bank_image);
    memset(&months_image, 0, sizeof months_image);
    bank_image.n_accounts = UINT32_MAX;
    bank_image.n_statements = UINT32_MAX;
    bank_image.n_lines = UINT32_MAX;
    bank_image.n_closed = UINT32_MAX;
    months_image.n_months = UINT32_MAX;
    months_image.n_marks = UINT32_MAX;
    months_image.n_classes = UINT32_MAX;
}

static void t_a_stored_count_past_the_cap_keeps_the_walk_inside(ctest_t *test) {
    monthcheck_list list;
    CHECK(test, monthcheck_bench_open());
    huge_counts();
    CHECK_EQ_I64(test, monthcheck_bench_preset("books.book", &bank_image, sizeof bank_image), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_preset("books.months", &months_image, sizeof months_image), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-03")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    world_reset();
    memcpy(&world_now()->bankbook.book, &bank_image, sizeof bank_image);
    memcpy(&world_now()->monthend.months, &months_image, sizeof months_image);
    CHECK(test, world_check("2026-11-01", "2026-12-09", &list));
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_STATEMENTS - 1u].state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_STATEMENTS - 1u].subject, 1);
}

static void t_a_stored_pending_of_a_bad_pair_answers_no_refusal(ctest_t *test) {
    CHECK(test, monthcheck_bench_open());
    memset(&raises_image, 0, sizeof raises_image);
    raises_image.pending[3] = (monthcheck_pending){.seq = STRAY_SEQ, .kind = BOOKS_NOTIFY_UNMATCHED, .used = 1};
    raises_image.pending[4] = (monthcheck_pending){.seq = STRAY_SEQ + 1u, .kind = 0x0D01, .used = 1};
    raises_image.pending[5] = (monthcheck_pending){.seq = STRAY_SEQ + 2u, .kind = BOOKS_NOTIFY_FISCAL_MISSING,
                                                   .used = 0};
    CHECK_EQ_I64(test, monthcheck_bench_preset("books.monthcheck_raises", &raises_image, sizeof raises_image), EVTEST_OK);
    for (uint64_t seq = STRAY_SEQ; seq <= STRAY_SEQ + 2u; seq++) {
        CHECK_EQ_I64(test, monthcheck_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
        CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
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
    folded = monthcheck_bench_fold(BOOKS_BANKBOOK_STATEMENT_SET, &statement, sizeof statement) == EVTEST_OK && folded;
    folded = monthcheck_bench_fold(BOOKS_BANKBOOK_LINE_SET, &line, sizeof line) == EVTEST_OK && folded;
    folded = monthcheck_bench_fold(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided) == EVTEST_OK && folded;
    bench_month_subject(subject, "2026-11-01", 0);
    folded = monthcheck_bench_tick(monthcheck_bench_at("2026-12-11")) == EVTEST_OK && folded;
    folded = monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, subject) == EVTEST_OK && folded;
    folded = monthcheck_bench_tick(monthcheck_bench_at("2026-12-11") + 60) == EVTEST_OK && folded;
    return monthcheck_bench_rejected(BOOKS_NOTIFY_MONTH_OPEN, subject) == EVTEST_OK && folded;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    books_monthend_closed closed = {.month_day = world_day("2026-10-01"), .person = WORLD_PERSON};
    CHECK(test, monthcheck_bench_open());
    CHECK(test, fold_life());
    CHECK_EQ_I64(test, monthcheck_bench_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed), EVTEST_OK);
    CHECK(test, monthend_month_closed(monthcheck_bench_months(), world_day("2026-10-01")));
    CHECK_EQ_U64(test, monthcheck_bench_bank()->lines[0].line.void_reason, BOOKS_VOID_DUPLICATE);
    keep_state();
    CHECK_EQ_I64(test, evtest_kit_refold(monthcheck_bench_kit()), EVTEST_OK);
    CHECK(test, state_kept());
    CHECK_EQ_U64(test, monthcheck_bench_months()->n_marks, 1);
}

CTEST_SUITE("monthcheck_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"a_stored_count_past_the_cap_keeps_the_walk_inside", t_a_stored_count_past_the_cap_keeps_the_walk_inside},
            {"a_stored_pending_of_a_bad_pair_answers_no_refusal", t_a_stored_pending_of_a_bad_pair_answers_no_refusal},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
