#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT };

static money_ledger_shared_ledger book;
static money_ledger_shared_ledger twin;
static money_ledger_shared_view views[SCENE_PAGE];

static bool fill_entries(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (ledger_scene_cash(&book, LEDGER_SHARED_IN, 100, NIGHT + (int32_t)(index % 40u)) != index + 1u) return false;
    }
    return true;
}

static uint32_t in_night_order(void) {
    uint32_t ordered = 1;
    for (uint32_t slot = 1; slot < LEDGER_SHARED_ENTRIES_CAP; slot++) {
        if (book.entries[book.order[slot - 1u]].night <= book.entries[book.order[slot]].night) ordered++;
    }
    return ordered;
}

static void t_entry_6144_is_accepted_and_6145_is_counted_not_applied(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK(test, fill_entries(LEDGER_SHARED_ENTRIES_CAP));
    CHECK_EQ_U64(test, book.n_entries, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 100, NIGHT), 0);
    CHECK_EQ_U64(test, book.n_rejected, 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 100 * (int64_t)LEDGER_SHARED_ENTRIES_CAP);
}

static void t_a_full_ledger_keeps_every_line_in_night_order(ctest_t *test) {
    money_ledger_shared_page page = {.skip = 0, .cap = SCENE_PAGE};
    money_ledger_shared_filter filter = ledger_scene_everything();
    ledger_scene_reset(&book);
    CHECK(test, fill_entries(LEDGER_SHARED_ENTRIES_CAP));
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, &page, views), SCENE_PAGE);
    CHECK_EQ_U64(test, page.matched, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, in_night_order(), LEDGER_SHARED_ENTRIES_CAP);
}

static void t_count_512_is_accepted_and_513_is_counted_not_applied(ctest_t *test) {
    ledger_scene_count given = ledger_scene_count_given(NIGHT, 100);
    ledger_scene_reset(&book);
    for (uint32_t index = 0; index < LEDGER_SHARED_COUNTS_CAP; index++) CHECK_EQ_U64(test, ledger_scene_record(&book, &given), index + 1u);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &given), 0);
    CHECK_EQ_U64(test, book.n_counts, LEDGER_SHARED_COUNTS_CAP);
    CHECK_EQ_U64(test, book.n_rejected, 1);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(&book, NIGHT), LEDGER_SHARED_COUNTS_CAP);
}

static void t_void_512_is_accepted_and_513_is_counted_not_applied(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK(test, fill_entries(LEDGER_SHARED_VOIDS_CAP + 1u));
    for (uint32_t index = 0; index < LEDGER_SHARED_VOIDS_CAP; index++) CHECK_EQ_U64(test, ledger_scene_void(&book, index + 1u, "typo"), index + 1u);
    CHECK_EQ_U64(test, ledger_scene_void(&book, LEDGER_SHARED_VOIDS_CAP + 1u, "typo"), 0);
    CHECK_EQ_U64(test, book.n_voids, LEDGER_SHARED_VOIDS_CAP);
    CHECK_EQ_U64(test, book.n_rejected, 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 100);
}

static void t_the_space_selector_counts_down_with_each_table(ctest_t *test) {
    money_ledger_shared_space space;
    ledger_scene_reset(&book);
    CHECK(test, fill_entries(3));
    CHECK_EQ_U64(test, ledger_scene_void(&book, 1, "typo"), 1);
    CHECK(test, money_ledger_shared_space_of(&book, &space));
    CHECK_EQ_U64(test, space.entries_free, LEDGER_SHARED_ENTRIES_CAP - 3u);
    CHECK_EQ_U64(test, space.counts_free, LEDGER_SHARED_COUNTS_CAP);
    CHECK_EQ_U64(test, space.voids_free, LEDGER_SHARED_VOIDS_CAP - 1u);
    CHECK_EQ_U64(test, space.text_free, LEDGER_SHARED_TEXT_POOL - 3u * 11u - 4u);
    CHECK(test, !money_ledger_shared_space_of(NULL, &space));
    CHECK(test, !money_ledger_shared_space_of(&book, NULL));
}

static void t_a_full_ledger_applied_again_changes_nothing(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    ledger_scene_reset(&book);
    CHECK(test, fill_entries(LEDGER_SHARED_ENTRIES_CAP));
    memcpy(&twin, &book, sizeof twin);
    ledger_scene_deliver(&book, SCENE_TIME_US, ledger_scene_entry_fact(1, &given));
    ledger_scene_deliver(&book, SCENE_TIME_US, ledger_scene_entry_fact(LEDGER_SHARED_ENTRIES_CAP, &given));
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

CTEST_SUITE("ledger_capacity",
    {"entry_6144_is_accepted_and_6145_is_counted_not_applied", t_entry_6144_is_accepted_and_6145_is_counted_not_applied},
    {"a_full_ledger_keeps_every_line_in_night_order", t_a_full_ledger_keeps_every_line_in_night_order},
    {"count_512_is_accepted_and_513_is_counted_not_applied", t_count_512_is_accepted_and_513_is_counted_not_applied},
    {"void_512_is_accepted_and_513_is_counted_not_applied", t_void_512_is_accepted_and_513_is_counted_not_applied},
    {"the_space_selector_counts_down_with_each_table", t_the_space_selector_counts_down_with_each_table},
    {"a_full_ledger_applied_again_changes_nothing", t_a_full_ledger_applied_again_changes_nothing})
