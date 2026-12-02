#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/fixture.h"

enum { HOP_ENTRY_BYTES = 48, ENTRY_STORED_AT = 16, ENTRY_RESERVED_AT = 17 };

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

static void put_le(unsigned char *bytes, uint64_t value, uint32_t width) {
    for (uint32_t index = 0; index < width; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static void t_a_kit_fold_folds_and_numbers_as_the_bench_does(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 3), EVTEST_OK);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL);
    if (log == NULL) return;
    CHECK_EQ_U64(test, log->count, 1);
    CHECK_EQ_U64(test, log->lines[0].kind, CHAIN_HOP1);
    CHECK_EQ_U64(test, log->lines[0].from, 2);
    CHECK_EQ_U64(test, log->lines[0].seq, 1);
    CHECK_EQ_U64(test, log->lines[0].cause, 0);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 3);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 2);
}

static void t_a_kit_fold_is_journaled_byte_for_byte(ctest_t *test) {
    unsigned char expected[HOP_ENTRY_BYTES] = {0};
    put_le(expected, CHAIN_HOP1, 2);
    put_le(expected + 4, sizeof(chain_hop), 4);
    put_le(expected + 8, CHAIN_TIME, 8);
    put_le(expected + 24, 1, 8);
    put_le(expected + 40, 2, 4);
    put_le(expected + 44, 3, 4);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 3), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
    CHECK_EQ_MEM(test, kit.extra.journal, HOP_ENTRY_BYTES, expected, sizeof expected);
}

static void t_a_stored_fold_is_journaled_with_its_flag(ctest_t *test) {
    chain_hop hop = {.from = 9, .depth = 9};
    evtest_event event = chain_event(CHAIN_HOP1, &hop, sizeof hop);
    event.stored = true;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, kit.extra.journal[ENTRY_STORED_AT], 1);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 9);
    event.stored = false;
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_INVALID);
}

static void t_a_fold_the_bench_refuses_is_not_journaled(ctest_t *test) {
    chain_hop hop = {.from = 1, .depth = 1};
    evtest_event event = chain_event(CHAIN_SEEN + 1, &hop, sizeof hop);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 0, 1), EVTEST_INVALID);
    event = chain_event(CHAIN_HOP1, &hop, sizeof hop - 1);
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_INVALID);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
}

static void t_a_journal_that_holds_exactly_the_fold_takes_it(ctest_t *test) {
    CHECK(test, open_journal(small_journal, HOP_ENTRY_BYTES));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 2);
}

static void t_a_full_journal_is_memory_and_leaves_state_and_numbers(ctest_t *test) {
    CHECK(test, open_journal(small_journal, HOP_ENTRY_BYTES));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_MEMORY);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 2);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
}

static void t_a_journal_one_byte_short_takes_nothing(ctest_t *test) {
    CHECK(test, open_journal(small_journal, HOP_ENTRY_BYTES - 1));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_MEMORY);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_a_kit_without_a_journal_folds_nothing(ctest_t *test) {
    CHECK(test, open_journal(NULL, 0));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_MEMORY);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_MEMORY);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_MEMORY);
}

static void t_kit_fold_arguments(ctest_t *test) {
    static evtest_kit closed;
    chain_hop hop = {.from = 1, .depth = 1};
    evtest_event event = chain_event(CHAIN_HOP1, NULL, sizeof hop);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_fold(NULL, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold(&closed, &event), EVTEST_ARG);
    kit.bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
}

static void t_refold_gives_every_record_its_number_and_cause(ctest_t *test) {
    static chain_log kept;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_LEFT | CHAIN_BOOK));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 2), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP2, 3, 2), EVTEST_OK);
    memcpy(&kept, chain_log_of(&kit.bench), sizeof kept);
    CHECK_EQ_U64(test, kept.count, 3);
    CHECK_EQ_U64(test, kept.lines[1].seq, 3);
    CHECK_EQ_U64(test, kept.lines[1].cause, 2);
    CHECK_EQ_U64(test, kept.lines[2].seq, 4);
    memset(&chain_books[0], 0xEE, sizeof chain_books[0]);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_MEM(test, chain_log_of(&kit.bench), sizeof kept, &kept, sizeof kept);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 5);
}

static void t_refold_resets_states_to_their_initial_content(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    evtest_kit_config extra = {.journal = small_journal, .journal_bytes = sizeof small_journal};
    ev_started started = {.starts = 9};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = 1};
    const fixture_clock_state *clock;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    clock = evtest_state(&kit.bench, "fixture.starts", NULL);
    CHECK(test, clock != NULL && clock->starts == FIXTURE_CLOCK_START);
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_OK);
    CHECK(test, clock != NULL && clock->starts == 9);
    fixture_clock.starts = 1234;
    fixture_totals.changes = 99;
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK(test, clock != NULL && clock->starts == 9);
    CHECK_EQ_U64(test, fixture_totals.changes, 0);
}

static void t_refold_without_a_journal_is_an_argument_error(ctest_t *test) {
    static evtest_kit closed;
    CHECK(test, open_journal(NULL, 0));
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_refold(NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_refold(&closed), EVTEST_ARG);
    CHECK(test, open_journal(small_journal, 0));
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
}

static void check_damage_is_refused(ctest_t *test, uint32_t place, unsigned char value) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    kit.extra.journal[place] = value;
    memset(&chain_books[0], 0x77, sizeof chain_books[0]);
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_refold_of_a_damaged_journal_changes_nothing(ctest_t *test) {
    check_damage_is_refused(test, ENTRY_RESERVED_AT, 1);
    check_damage_is_refused(test, ENTRY_STORED_AT, 2);
    check_damage_is_refused(test, 4, 7);
    check_damage_is_refused(test, 5, 1);
    check_damage_is_refused(test, 1, 0x30);
    check_damage_is_refused(test, 2, 1);
}

static void t_refold_of_a_journal_length_past_its_size_changes_nothing(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    kit.journal_used = CHAIN_JOURNAL_BYTES + 8;
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_MEMORY);
    kit.journal_used = HOP_ENTRY_BYTES - 8;
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    kit.journal_used = HOP_ENTRY_BYTES;
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
}

static void t_folds_made_on_the_bench_directly_are_not_journaled(ctest_t *test) {
    chain_hop hop = {.from = 1, .depth = 3};
    evtest_event event = chain_event(CHAIN_HOP1, &hop, sizeof hop);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_fold(&kit.bench, &event), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 3);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 0);
}

static void t_state_always_equals_an_independent_fold_of_the_journal(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP3, 2, 3), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 2), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

CTEST_SUITE("kit_journal",
            {"a_kit_fold_folds_and_numbers_as_the_bench_does", t_a_kit_fold_folds_and_numbers_as_the_bench_does},
            {"a_kit_fold_is_journaled_byte_for_byte", t_a_kit_fold_is_journaled_byte_for_byte},
            {"a_stored_fold_is_journaled_with_its_flag", t_a_stored_fold_is_journaled_with_its_flag},
            {"a_fold_the_bench_refuses_is_not_journaled", t_a_fold_the_bench_refuses_is_not_journaled},
            {"a_journal_that_holds_exactly_the_fold_takes_it", t_a_journal_that_holds_exactly_the_fold_takes_it},
            {"a_full_journal_is_memory_and_leaves_state_and_numbers",
             t_a_full_journal_is_memory_and_leaves_state_and_numbers},
            {"a_journal_one_byte_short_takes_nothing", t_a_journal_one_byte_short_takes_nothing},
            {"a_kit_without_a_journal_folds_nothing", t_a_kit_without_a_journal_folds_nothing},
            {"kit_fold_arguments", t_kit_fold_arguments},
            {"refold_gives_every_record_its_number_and_cause", t_refold_gives_every_record_its_number_and_cause},
            {"refold_resets_states_to_their_initial_content", t_refold_resets_states_to_their_initial_content},
            {"refold_without_a_journal_is_an_argument_error", t_refold_without_a_journal_is_an_argument_error},
            {"refold_of_a_damaged_journal_changes_nothing", t_refold_of_a_damaged_journal_changes_nothing},
            {"refold_of_a_journal_length_past_its_size_changes_nothing",
             t_refold_of_a_journal_length_past_its_size_changes_nothing},
            {"folds_made_on_the_bench_directly_are_not_journaled", t_folds_made_on_the_bench_directly_are_not_journaled},
            {"state_always_equals_an_independent_fold_of_the_journal",
             t_state_always_equals_an_independent_fold_of_the_journal})
