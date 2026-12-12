#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { STATE_QUIET, STATE_DUE, STATE_FLYING, STATE_FLYING_A_MINUTE, STATE_BACKING_OFF, STATE_NOT_CONFIGURED, STATES };

enum { INPUT_TICK_WITHOUT_TIME, INPUT_TICK, INPUT_DONE, INPUT_DONE_OTHER_CALL, INPUT_LISTED, INPUT_LISTED_BAD, INPUTS };

static const uint8_t expected_counts[STATES][INPUTS] = {
    {0, 0, 0, 0, 1, 0}, {0, 2, 0, 0, 1, 0}, {0, 0, 1, 0, 1, 0},
    {1, 1, 1, 0, 1, 0}, {0, 0, 0, 0, 1, 0}, {0, 0, 0, 0, 1, 0},
};

enum { SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

static icash_sync_sync image;

static void t_selector_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(icash_sync_sync), 4536);
    CHECK_EQ_U64(test, sizeof(icash_sync_fetched), 8);
    CHECK_EQ_U64(test, sizeof(icash_sync_sent), 16);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, arg), 0);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, last_ok_utc), 56);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, left_s), 120);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, call), 160);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, queue_head), 208);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, last_outcome), 214);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, reason), 240);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, book), 304);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, queue), 432);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, fetched), 2480);
    CHECK_EQ_U64(test, offsetof(icash_sync_sync, wake_s), 4528);
    CHECK_EQ_U64(test, offsetof(icash_sync_fetched, status), 4);
}

static void t_constants_match_the_contract(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_SYNC_QUEUE_CAP, 512);
    CHECK_EQ_U64(test, ICASH_SYNC_FETCHED_CAP, 256);
    CHECK_EQ_U64(test, ICASH_SYNC_CATALOG_S, 600);
    CHECK_EQ_U64(test, ICASH_SYNC_RECEIPTS_RUNNING_S, 120);
    CHECK_EQ_U64(test, ICASH_SYNC_RECEIPTS_IDLE_S, 900);
    CHECK_EQ_U64(test, ICASH_SYNC_RETRY_CAP_S, 900);
    CHECK_EQ_U64(test, ICASH_SYNC_DETAIL_BUDGET, 900);
    CHECK_EQ_U64(test, ICASH_SYNC_GIVE_UP_S, 60);
    CHECK_EQ_U64(test, ICASH_SYNC_BUDGET_LIST_MS, 15000);
    CHECK_EQ_U64(test, ICASH_SYNC_BUDGET_MS, 10000);
    CHECK_EQ_U64(test, ICASH_SYNC_REASON_BYTES, POS_REASON_BYTES);
}

static bool handles(uint16_t kind, uint16_t emits) {
    for (uint16_t index = 0; index < icash_sync_module.handler_count; index++) {
        const ev_handler *row = &icash_sync_module.handlers[index];
        if (row->kind == kind) return row->emit_count == emits;
    }
    return false;
}

static void t_the_module_handles_thirteen_kinds_and_reads_three_selectors(ctest_t *test) {
    CHECK_EQ_U64(test, icash_sync_module.handler_count, 13);
    CHECK(test, handles(ICASH_CLOCK_TICK, 4));
    CHECK(test, handles(ICASH_OUTCALL_DONE, 6));
    CHECK(test, handles(ICASH_LISTED, 2));
    CHECK(test, handles(EV_KIND_STEP_REFUSED, 2));
    CHECK_EQ_U64(test, icash_sync_module.read_count, 3);
    CHECK(test, strcmp(icash_sync_module.reads[1].selector, "outside.money") == 0);
    CHECK(test, strcmp(icash_sync_module.reads[2].selector, "outside.venue") == 0);
    CHECK_EQ_U64(test, icash_sync_module.slot_count, 1);
    CHECK(test, icash_sync_module.slots[0] == &sync_run_wanted_entry);
}

static void t_the_wake_only_handlers_post_one_wake(ctest_t *test) {
    CHECK(test, handles(EV_KIND_STARTED, 1));
    CHECK(test, handles(ICASH_PULL_AGAIN, 1));
    CHECK(test, handles(SLOT_RUN_WANTED, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_POS_GROUP_SET, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_POS_CHANGE_SET, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_POS_CATEGORY_SET, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, 1));
    CHECK(test, handles(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, 1));
    CHECK_EQ_U64(test, icash_sync_module.scratch_bytes, ICASH_SYNC_SCRATCH_BYTES);
}

static void t_the_fold_owns_the_sync_selector_and_takes_fourteen_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, icash_sync_module.selector_count, 1);
    CHECK(test, strcmp(icash_sync_module.selectors[0].name, "icash.sync") == 0);
    CHECK_EQ_U64(test, icash_sync_module.selectors[0].fold_count, 14);
    CHECK_EQ_U64(test, icash_sync_module.state_bytes, sizeof(icash_sync_state));
}

static void t_the_wiring_opens_in_the_bench_with_its_neighbours(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, bench_sync() != NULL);
    CHECK(test, bench_money() != NULL);
    CHECK(test, icash_sync_bench_venue() != NULL);
}

static void shape(int state) {
    if (state == STATE_FLYING_A_MINUTE) image.left_s[ICASH_SYNC_COUNT_CALL] = 1;
    if (state == STATE_FLYING_A_MINUTE) image.fresh = 0;
    if (state == STATE_BACKING_OFF) image.left_s[ICASH_SYNC_COUNT_RETRY] = 100;
    if (state == STATE_NOT_CONFIGURED) image.not_configured = 1;
    if (state == STATE_NOT_CONFIGURED) image.left_s[ICASH_SYNC_COUNT_CONFIG] = 100;
}

static bool enter(int state) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    if (!bench_reset() || (state == STATE_QUIET && !bench_quiet())) return false;
    if ((state == STATE_FLYING || state == STATE_FLYING_A_MINUTE) && !bench_in_flight(ICASH_OP_DELETED, &arg)) {
        return false;
    }
    image = *bench_sync();
    shape(state);
    return bench_preset(&image);
}

static evtest_rc feed(int input) {
    const uint32_t ids[] = {31};
    icash_listed listed = bench_listed(ICASH_LISTING_COMPLETED, ids, 1, ICASH_LISTED_END);
    outcall_done done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    icash_sync_bench_at(input == INPUT_TICK_WITHOUT_TIME ? 0 : BENCH_EVENING);
    if (input == INPUT_TICK_WITHOUT_TIME || input == INPUT_TICK) return bench_tick_deliver(0);
    if (input == INPUT_DONE_OTHER_CALL) done.call++;
    if (input == INPUT_DONE || input == INPUT_DONE_OTHER_CALL) {
        return bench_deliver(ICASH_OUTCALL_DONE, &done, sizeof done, false);
    }
    if (input == INPUT_LISTED_BAD) listed.listing = ICASH_LISTING_OPEN + 1u;
    return bench_deliver(ICASH_LISTED, &listed, sizeof listed, true);
}

static void t_every_cell_of_the_table_emits_what_it_should(ctest_t *test) {
    bool all = true;
    for (int state = 0; state < STATES; state++) {
        for (int input = 0; input < INPUTS; input++) {
            all = enter(state) && feed(input) == EVTEST_OK && all;
            all = all && icash_sync_bench_outputs() == expected_counts[state][input];
        }
    }
    CHECK(test, all);
}

static void t_no_cell_emits_more_than_three(ctest_t *test) {
    uint32_t most = 0;
    for (int state = 0; state < STATES; state++) {
        for (int input = 0; input < INPUTS; input++) {
            if (enter(state) && feed(input) == EVTEST_OK && icash_sync_bench_outputs() > most) most = icash_sync_bench_outputs();
        }
    }
    CHECK_EQ_U64(test, most, 2);
}

CTEST_SUITE("icash_sync_layout",
            {"selector_sizes_and_offsets_are_pinned", t_selector_sizes_and_offsets_are_pinned},
            {"constants_match_the_contract", t_constants_match_the_contract},
            {"the_module_handles_thirteen_kinds_and_reads_three_selectors",
             t_the_module_handles_thirteen_kinds_and_reads_three_selectors},
            {"the_wake_only_handlers_post_one_wake", t_the_wake_only_handlers_post_one_wake},
            {"the_fold_owns_the_sync_selector_and_takes_fourteen_kinds",
             t_the_fold_owns_the_sync_selector_and_takes_fourteen_kinds},
            {"the_wiring_opens_in_the_bench_with_its_neighbours", t_the_wiring_opens_in_the_bench_with_its_neighbours},
            {"every_cell_of_the_table_emits_what_it_should", t_every_cell_of_the_table_emits_what_it_should},
            {"no_cell_emits_more_than_three", t_no_cell_emits_more_than_three})
