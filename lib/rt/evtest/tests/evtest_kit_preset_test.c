#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

enum { TALLY_SELECTOR = 1, PRESET_ENTRY_BYTES = 40 + sizeof(chain_tally) };

static evtest_kit kit;
static _Alignas(8) unsigned char small_journal[256];
static chain_book_state before;

static bool open_journal(unsigned char *journal, uint32_t bytes) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    evwire_report report;
    extra.journal = journal;
    extra.journal_bytes = bytes;
    return evtest_kit_open(&kit, &config, &extra, &report) == EVTEST_OK;
}

static evtest_rc preset_tally(uint64_t folds, uint64_t weight) {
    chain_tally tally = {.folds = folds, .weight = weight, .refusals = 0, .last_cause = 0};
    return evtest_kit_preset(&kit, "chain.tally", &tally, sizeof tally);
}

static void t_preset_sets_the_state_of_a_selector(ctest_t *test) {
    chain_tally expected = {.folds = 40, .weight = 41, .refusals = 0, .last_cause = 0};
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, preset_tally(40, 41), EVTEST_OK);
    CHECK_EQ_MEM(test, chain_tally_of(&kit.bench), sizeof expected, &expected, sizeof expected);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
}

static void t_preset_is_journaled_with_its_selector(ctest_t *test) {
    unsigned char head[PRESET_ENTRY_BYTES - sizeof(chain_tally)] = {0};
    chain_tally tally = {.folds = 40, .weight = 41, .refusals = 0, .last_cause = 0};
    head[0] = 0xFF;
    head[1] = 0xFF;
    head[2] = TALLY_SELECTOR;
    head[4] = sizeof(chain_tally);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, preset_tally(40, 41), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, PRESET_ENTRY_BYTES);
    CHECK_EQ_MEM(test, kit.extra.journal, sizeof head, head, sizeof head);
    CHECK_EQ_MEM(test, kit.extra.journal + sizeof head, sizeof tally, &tally, sizeof tally);
}

static void t_preset_of_the_wrong_size_is_an_argument_error(ctest_t *test) {
    chain_tally tally[2] = {{.folds = 5}, {.folds = 6}};
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", tally, sizeof tally[0] - 1), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", tally, sizeof tally[0] + 8), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", tally, 0), EVTEST_ARG);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_preset_of_an_unknown_selector_is_an_argument_error(ctest_t *test) {
    chain_tally tally = {.folds = 5};
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.missing", &tally, sizeof tally), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tallyx", &tally, sizeof tally), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, NULL, &tally, sizeof tally), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", NULL, sizeof tally), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(NULL, "chain.tally", &tally, sizeof tally), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_preset_by_the_subsystem_name_of_a_selector(ctest_t *test) {
    chain_tally tally = {.folds = 5};
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain/chain.tally", &tally, sizeof tally), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 5);
}

static void t_preset_needs_journal_room(ctest_t *test) {
    CHECK(test, open_journal(small_journal, PRESET_ENTRY_BYTES - 1));
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, preset_tally(7, 7), EVTEST_MEMORY);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
    CHECK(test, open_journal(small_journal, PRESET_ENTRY_BYTES));
    CHECK_EQ_I64(test, preset_tally(7, 7), EVTEST_OK);
    CHECK_EQ_I64(test, preset_tally(8, 8), EVTEST_MEMORY);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 7);
    CHECK(test, open_journal(NULL, 0));
    CHECK_EQ_I64(test, preset_tally(7, 7), EVTEST_MEMORY);
}

static void t_a_fold_after_a_preset_builds_on_it(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, preset_tally(UINT64_MAX - 1, UINT64_MAX - 2), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, UINT64_MAX);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, UINT64_MAX);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, UINT64_MAX);
}

static void t_a_preset_count_at_its_limit_reaches_the_fold(ctest_t *test) {
    static chain_log full;
    memset(&full, 0, sizeof full);
    full.count = UINT32_MAX;
    full.dropped = UINT32_MAX - 1;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.log", &full, sizeof full), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, UINT32_MAX);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->dropped, UINT32_MAX);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->dropped, UINT32_MAX);
}

static void t_refold_reapplies_folds_and_presets_in_order(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 3), EVTEST_OK);
    CHECK_EQ_I64(test, preset_tally(100, 7), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP2, 2, 2), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 101);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 9);
    memcpy(&before, &chain_books[0], sizeof before);
    memset(&chain_books[0], 0x5C, sizeof chain_books[0]);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
}

static void t_a_preset_wins_over_the_folds_before_it_on_refold(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 3), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP2, 2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, preset_tally(0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 0);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 2);
}

static void t_a_preset_survives_a_refused_delivery(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, preset_tally(12, 34), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_WRITE_STATE, 3), EVTEST_REFUSED);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 12);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 34);
}

static void t_preset_from_the_state_itself_is_a_copy(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, preset_tally(3, 4), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", &chain_books[0].tally, sizeof(chain_tally)), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 4);
    CHECK_EQ_U64(test, kit.journal_used, 2 * PRESET_ENTRY_BYTES);
}

CTEST_SUITE("kit_preset",
            {"preset_sets_the_state_of_a_selector", t_preset_sets_the_state_of_a_selector},
            {"preset_is_journaled_with_its_selector", t_preset_is_journaled_with_its_selector},
            {"preset_of_the_wrong_size_is_an_argument_error", t_preset_of_the_wrong_size_is_an_argument_error},
            {"preset_of_an_unknown_selector_is_an_argument_error", t_preset_of_an_unknown_selector_is_an_argument_error},
            {"preset_by_the_subsystem_name_of_a_selector", t_preset_by_the_subsystem_name_of_a_selector},
            {"preset_needs_journal_room", t_preset_needs_journal_room},
            {"a_fold_after_a_preset_builds_on_it", t_a_fold_after_a_preset_builds_on_it},
            {"a_preset_count_at_its_limit_reaches_the_fold", t_a_preset_count_at_its_limit_reaches_the_fold},
            {"refold_reapplies_folds_and_presets_in_order", t_refold_reapplies_folds_and_presets_in_order},
            {"a_preset_wins_over_the_folds_before_it_on_refold", t_a_preset_wins_over_the_folds_before_it_on_refold},
            {"a_preset_survives_a_refused_delivery", t_a_preset_survives_a_refused_delivery},
            {"preset_from_the_state_itself_is_a_copy", t_preset_from_the_state_itself_is_a_copy})
