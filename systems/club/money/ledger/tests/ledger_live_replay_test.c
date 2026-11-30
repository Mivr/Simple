#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum {
    FIRST_NIGHT = LGFX_NIGHT - 110,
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

typedef struct {
    int64_t book;
    int64_t books[HISTORY_COUNTS];
    int64_t differences[HISTORY_COUNTS];
    uint32_t counts;
    bool failed;
} history_t;

static lgfx_store_t g_store, g_replayed;
static history_t g_history;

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
    uint8_t direction = slot == 0 ? LEDGER_IN : LEDGER_OUT;
    ledger_entry_t row = lgfx_imported(direction, row_cents(night, slot), night, slot + 1u);
    if (lgfx_import(&g_store, &row) == 0) g_history.failed = true;
    g_history.book += row.direction == LEDGER_IN ? row.amount_cents : -(int64_t)row.amount_cents;
}

static void import_count(int32_t night, uint32_t key) {
    uint32_t index = g_history.counts;
    int64_t difference = difference_for(index);
    ledger_count_t count = lgfx_imported_count(night, key, (int32_t)(g_history.book + difference));
    if (index >= HISTORY_COUNTS || lgfx_record(&g_store, &count) != index + 1u) {
        g_history.failed = true;
        return;
    }
    g_history.books[index] = g_history.book;
    g_history.differences[index] = difference;
    g_history.book += difference;
    g_history.counts++;
}

static void import_night(uint32_t number) {
    int32_t night = FIRST_NIGHT + (int32_t)number;
    uint32_t rows = number <= NIGHTS_OF_THREE_ROWS ? 3u : 2u;
    uint32_t slot;
    for (slot = 0; slot < rows; slot++) import_row(night, slot);
    if (number % COUNT_EVERY_NIGHTS == 0) import_count(night, rows + 1u);
    if (number == IMPORTED_NIGHTS) import_count(night, rows + 2u);
}

static void import_history(void) {
    ledger_entry_t opening = lgfx_imported(LEDGER_IN, OPENING_CENTS, FIRST_NIGHT, 0);
    uint32_t number;
    opening.kind = LEDGER_KIND_OPENING;
    if (lgfx_import(&g_store, &opening) != 1) g_history.failed = true;
    g_history.book = OPENING_CENTS;
    for (number = 1; number <= IMPORTED_NIGHTS; number++) import_night(number);
}

static bool add_and_void_verification_entries(void) {
    ledger_entry_t labelled = lgfx_entry(LEDGER_IN, 1, CURRENT_NIGHT);
    ledger_entry_t till = lgfx_typed(LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 13100, TILL_NIGHT);
    till.till = LEDGER_TILL_BOTH;
    if (lgfx_add(&g_store, &labelled) != LAST_IMPORTED_ENTRY + 1u || lgfx_void(&g_store, 288, 0) != 1) return false;
    return lgfx_add(&g_store, &till) == LAST_IMPORTED_ENTRY + 2u && lgfx_void(&g_store, 289, 0) == 2;
}

static bool build_production_shape(void) {
    lgfx_reset(&g_store);
    lgfx_log_reset();
    memset(&g_history, 0, sizeof g_history);
    import_history();
    return !g_history.failed && g_history.counts == HISTORY_COUNTS && add_and_void_verification_entries();
}

static uint32_t corrections(const ledger_slice_t *ledger) {
    uint32_t count, found = 0;
    for (count = 1; count <= ledger->n_counts; count++) {
        if (ledger_count(ledger, count)->correction_entry != 0) found++;
    }
    return found;
}

static bool counts_match_history(const ledger_slice_t *ledger) {
    uint32_t count;
    for (count = 1; count <= HISTORY_COUNTS; count++) {
        ledger_count_view_t view;
        if (!ledger_count_view(ledger, count, &view)) return false;
        if (view.book_cents != g_history.books[count - 1u]) return false;
        if (ledger_count(ledger, count)->book_cents != view.book_cents) return false;
        if (view.difference_cents != g_history.differences[count - 1u]) return false;
    }
    return true;
}

static bool replay_equals_store(void) {
    lgfx_replay(&g_replayed);
    if (memcmp(&g_replayed.ledger, &g_store.ledger, sizeof g_store.ledger) != 0) return false;
    return memcmp(&g_replayed.texts, &g_store.texts, sizeof g_store.texts) == 0;
}

static void t_a_log_shaped_like_production_folds_to_its_books_and_differences(ctest_t *t) {
    CHECK(t, build_production_shape());
    CHECK_EQ_U64(t, g_store.ledger.n_entries, LAST_IMPORTED_ENTRY + 2u);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, HISTORY_COUNTS);
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 2);
    CHECK_EQ_U64(t, corrections(&g_store.ledger), HISTORY_CORRECTIONS);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 0);
    CHECK(t, counts_match_history(&g_store.ledger));
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), g_history.book);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, CURRENT_NIGHT), g_history.book);
    CHECK_EQ_U64(t, ledger_till_entry(&g_store.ledger, TILL_NIGHT), 0);
    CHECK_EQ_I64(t, ledger_till_cash(&g_store.ledger, TILL_NIGHT), 0);
    CHECK(t, replay_equals_store());
    CHECK(t, counts_match_history(&g_replayed.ledger));
    CHECK_EQ_I64(t, ledger_balance(&g_replayed.ledger), g_history.book);
}

static void t_a_count_after_the_last_real_line_is_now_accepted(ctest_t *t) {
    ledger_count_view_t view;
    CHECK(t, build_production_shape());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, FIRST_NIGHT + IMPORTED_NIGHTS + 1, (int32_t)g_history.book, true), 22);
    CHECK(t, ledger_count_view(&g_store.ledger, 22, &view));
    CHECK_EQ_I64(t, view.book_cents, g_history.book);
    CHECK_EQ_I64(t, view.difference_cents, 0);
    CHECK_EQ_U64(t, view.previous, HISTORY_COUNTS);
    CHECK_EQ_U64(t, view.since_voided, 0);
    CHECK_EQ_U64(t, ledger_last_count(&g_store.ledger, LEDGER_NIGHT_MAX), 22);
    CHECK(t, counts_match_history(&g_store.ledger));
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), g_history.book);
    CHECK(t, replay_equals_store());
}

static void t_a_count_inside_the_imported_history_is_still_refused(ctest_t *t) {
    CHECK(t, build_production_shape());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, FIRST_NIGHT + IMPORTED_NIGHTS - 1, 0, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_COUNT_NOT_LAST);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, HISTORY_COUNTS);
}

CTEST_SUITE("ledger_live_replay",
    {"a_log_shaped_like_production_folds_to_its_books_and_differences",
     t_a_log_shaped_like_production_folds_to_its_books_and_differences},
    {"a_count_after_the_last_real_line_is_now_accepted", t_a_count_after_the_last_real_line_is_now_accepted},
    {"a_count_inside_the_imported_history_is_still_refused",
     t_a_count_inside_the_imported_history_is_still_refused})
