#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum {
    FIRST_NIGHT = BENCH_NIGHT - 110,
    IMPORTED_NIGHTS = 100,
    NIGHTS_OF_THREE_ROWS = 70,
    COUNT_EVERY_NIGHTS = 5,
    HISTORY_COUNTS = 21,
    HISTORY_CORRECTIONS = 16,
    OPENING_CENTS = 300000,
    TILL_NIGHT = FIRST_NIGHT + 104,
    CURRENT_NIGHT = FIRST_NIGHT + 107,
    LAST_IMPORTED_ENTRY = 287
};

typedef struct history_t {
    int64_t book;
    int64_t books[HISTORY_COUNTS];
    int64_t differences[HISTORY_COUNTS];
    uint32_t counts;
    bool failed;
} history_t;

static history_t history;
static money_ledger_shared_ledger kept;

static int64_t difference_for(uint32_t count) {
    int64_t size = (int64_t)((count * 733u) % 4000u) + 100;
    if (count % 4u == 1u && count < 20u) return 0;
    return count % 2u == 0 ? -size : size;
}

static int32_t row_cents(int32_t night, uint32_t slot) {
    if (slot == 0) return (int32_t)(20000u + (uint32_t)night * 37u % 5000u);
    return (int32_t)(4000u + ((uint32_t)night * 11u + slot * 7u) % 3000u);
}

static void import_row(int32_t night, uint32_t slot) {
    uint8_t direction = slot == 0 ? LEDGER_SHARED_IN : LEDGER_SHARED_OUT;
    bench_entry row = bench_cash(direction, row_cents(night, slot), night);
    if (bench_import(&row, slot + 1u) == 0) history.failed = true;
    history.book += direction == LEDGER_SHARED_IN ? row.add.amount_cents : -(int64_t)row.add.amount_cents;
}

static void import_count(int32_t night, uint32_t key) {
    uint32_t index = history.counts;
    int64_t difference = difference_for(index);
    if (index >= HISTORY_COUNTS || bench_import_count(night, key, (int32_t)(history.book + difference)) != index + 1u) {
        history.failed = true;
        return;
    }
    history.books[index] = history.book;
    history.differences[index] = difference;
    history.book += difference;
    history.counts++;
}

static void import_night(uint32_t number) {
    int32_t night = FIRST_NIGHT + (int32_t)number;
    uint32_t rows = number <= NIGHTS_OF_THREE_ROWS ? 3u : 2u;
    for (uint32_t slot = 0; slot < rows; slot++) import_row(night, slot);
    if (number % COUNT_EVERY_NIGHTS == 0) import_count(night, rows + 1u);
    if (number == IMPORTED_NIGHTS) import_count(night, rows + 2u);
}

static void import_history(void) {
    bench_entry opening = bench_typed(LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS,
                                      OPENING_CENTS);
    opening.add.night = FIRST_NIGHT;
    if (bench_import(&opening, 0) != 1) history.failed = true;
    history.book = OPENING_CENTS;
    for (uint32_t number = 1; number <= IMPORTED_NIGHTS; number++) import_night(number);
}

static bool add_and_void_verification_entries(void) {
    bench_entry labelled = bench_cash(LEDGER_SHARED_IN, 1, CURRENT_NIGHT);
    bench_entry till = bench_cash(LEDGER_SHARED_IN, 13100, TILL_NIGHT);
    till.add.till = LEDGER_SHARED_TILL_BOTH;
    ledger_bench_at(bench_time_of(CURRENT_NIGHT));
    if (bench_add(&labelled) != LAST_IMPORTED_ENTRY + 1u || bench_void_entry(288, 0) != 1) return false;
    return bench_add(&till) == LAST_IMPORTED_ENTRY + 2u && bench_void_entry(289, 0) == 2;
}

static bool build_production_shape(void) {
    memset(&history, 0, sizeof history);
    if (!bench_open()) return false;
    import_history();
    return !history.failed && history.counts == HISTORY_COUNTS && add_and_void_verification_entries();
}

static uint32_t corrections(const money_ledger_shared_ledger *ledger) {
    uint32_t found = 0;
    for (uint32_t count = 1; count <= ledger->n_counts; count++) {
        if (money_ledger_shared_count_of(ledger, count)->correction_entry != 0) found++;
    }
    return found;
}

static bool counts_match_history(const money_ledger_shared_ledger *ledger) {
    for (uint32_t count = 1; count <= HISTORY_COUNTS; count++) {
        money_ledger_shared_count_view view;
        if (!money_ledger_shared_count_view_of(ledger, count, &view)) return false;
        if (view.book_cents != history.books[count - 1u]) return false;
        if (money_ledger_shared_count_of(ledger, count)->book_cents != view.book_cents) return false;
        if (view.difference_cents != history.differences[count - 1u]) return false;
    }
    return true;
}

static bool replay_equals_store(void) {
    kept = *bench_ledger();
    if (evtest_kit_refold(money_ledger_bench_kit()) != EVTEST_OK) return false;
    return memcmp(&kept, bench_ledger(), sizeof kept) == 0;
}

static void t_a_log_shaped_like_production_folds_to_its_books_and_differences(ctest_t *test) {
    const money_ledger_shared_ledger *ledger;
    CHECK(test, build_production_shape());
    ledger = bench_ledger();
    CHECK_EQ_U64(test, ledger->n_entries, LAST_IMPORTED_ENTRY + 2u);
    CHECK_EQ_U64(test, ledger->n_counts, HISTORY_COUNTS);
    CHECK_EQ_U64(test, ledger->n_voids, 2);
    CHECK_EQ_U64(test, corrections(ledger), HISTORY_CORRECTIONS);
    CHECK_EQ_U64(test, ledger->n_rejected, 0);
    CHECK(test, counts_match_history(ledger));
    CHECK_EQ_I64(test, money_ledger_shared_balance(ledger), history.book);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(ledger, CURRENT_NIGHT), history.book);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(ledger, TILL_NIGHT), 0);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(ledger, TILL_NIGHT), 0);
    CHECK(test, replay_equals_store());
    CHECK(test, counts_match_history(bench_ledger()));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), history.book);
}

static void t_a_count_after_the_last_real_line_is_now_accepted(ctest_t *test) {
    money_ledger_shared_count_view view;
    CHECK(test, build_production_shape());
    CHECK_EQ_U64(test, bench_record_cash(FIRST_NIGHT + IMPORTED_NIGHTS + 1, (int32_t)history.book, true), 22);
    CHECK(test, money_ledger_shared_count_view_of(bench_ledger(), 22, &view));
    CHECK_EQ_I64(test, view.book_cents, history.book);
    CHECK_EQ_I64(test, view.difference_cents, 0);
    CHECK_EQ_U64(test, view.previous, HISTORY_COUNTS);
    CHECK_EQ_U64(test, view.since_voided, 0);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(bench_ledger(), LEDGER_SHARED_NIGHT_MAX), 22);
    CHECK(test, counts_match_history(bench_ledger()));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), history.book);
    CHECK(test, replay_equals_store());
}

static void t_a_count_inside_the_imported_history_is_still_refused(ctest_t *test) {
    CHECK(test, build_production_shape());
    CHECK_EQ_U64(test, bench_record_cash(FIRST_NIGHT + IMPORTED_NIGHTS - 1, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
    CHECK_EQ_U64(test, bench_ledger()->n_counts, HISTORY_COUNTS);
}

CTEST_SUITE("ledger_live_replay",
    {"a_log_shaped_like_production_folds_to_its_books_and_differences",
     t_a_log_shaped_like_production_folds_to_its_books_and_differences},
    {"a_count_after_the_last_real_line_is_now_accepted", t_a_count_after_the_last_real_line_is_now_accepted},
    {"a_count_inside_the_imported_history_is_still_refused", t_a_count_inside_the_imported_history_is_still_refused})
