#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum {
    STATE_QUIET,
    STATE_DUE,
    STATE_FLYING,
    STATE_FLYING_TWO_MINUTES,
    STATE_PUSHING,
    STATE_BACKING_OFF,
    STATE_NOT_CONFIGURED,
    STATES
};

enum { INPUT_TICK_WITHOUT_TIME, INPUT_TICK, INPUT_DONE, INPUT_DONE_OTHER_CALL, INPUT_REFUSAL_OTHER_SYSTEM, INPUT_REFUSAL, INPUTS };

enum { BOOKED_SEQ = 77 };

static const uint64_t notes_hash_of_foobar = 0x85944171f73967e8u;

static const uint8_t expected_counts[STATES][INPUTS] = {
    {0, 0, 0, 0, 0, 0}, {0, 2, 0, 0, 0, 0}, {0, 0, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0},
    {0, 0, 2, 0, 0, 1}, {0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0},
};

static d1_sync_sync image;

static void t_selector_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(d1_sync_sync), 600);
    CHECK_EQ_U64(test, sizeof(d1_sync_stream), 64);
    CHECK_EQ_U64(test, sizeof(d1_sync_sent), 16);
    CHECK_EQ_U64(test, sizeof(d1_sync_clock), 16);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, cursor_id), 8);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, arg), 24);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, left_s), 80);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, fresh), 116);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, call), 120);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, push_rounds), 132);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, book), 144);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, stream), 272);
    CHECK_EQ_U64(test, offsetof(d1_sync_sync, wake_s), 592);
    CHECK_EQ_U64(test, offsetof(d1_sync_stream, pages), 56);
}

static void t_constants_match_the_contract(ctest_t *test) {
    CHECK_EQ_U64(test, D1_SYNC_RESV_PERIOD_S, 60);
    CHECK_EQ_U64(test, D1_SYNC_CALENDAR_PERIOD_S, 600);
    CHECK_EQ_U64(test, D1_SYNC_RECONCILE_PERIOD_S, 3600);
    CHECK_EQ_U64(test, D1_SYNC_RETRY_MAX_S, 900);
    CHECK_EQ_U64(test, D1_SYNC_GIVE_UP_S, 120);
    CHECK_EQ_U64(test, D1_SYNC_CALL_COST_S, 6);
    CHECK_EQ_U64(test, D1_SYNC_BURST_CALLS, 20);
    CHECK_EQ_U64(test, D1_SYNC_OVERLAP_MS, 120000);
    CHECK_EQ_U64(test, D1_SYNC_BUDGET_WRITE_MS, OUTCALL_BUDGET_MAX_MS);
    CHECK_EQ_U64(test, D1_SYNC_COUNTS, 9);
}

static bool handles(uint16_t kind, uint16_t emits) {
    for (uint16_t index = 0; index < d1_sync_module.handler_count; index++) {
        const ev_handler *row = &d1_sync_module.handlers[index];
        if (row->kind == kind) return row->emit_count == emits;
    }
    return false;
}

static void t_the_module_handles_eleven_kinds_and_reads_two_selectors(ctest_t *test) {
    CHECK_EQ_U64(test, d1_sync_module.handler_count, 11);
    CHECK(test, handles(D1_CLOCK_TICK, 4));
    CHECK(test, handles(D1_OUTCALL_DONE, 4));
    CHECK(test, handles(EV_KIND_STEP_REFUSED, 2));
    CHECK(test, handles(EV_KIND_STARTED, 1) && handles(D1_PULL_AGAIN, 1) && handles(OUTSIDE_FOREIGN_RESERVATIONS_SET, 1));
    CHECK_EQ_U64(test, d1_sync_module.scratch_bytes, D1_SYNC_SCRATCH_BYTES);
    CHECK_EQ_U64(test, d1_sync_module.read_count, 2);
    CHECK(test, strcmp(d1_sync_module.reads[1].selector, "outside.venue") == 0);
    CHECK_EQ_U64(test, d1_sync_module.slot_count, 1);
    CHECK(test, d1_sync_module.slots[0] == &sync_run_wanted_entry);
}

static void t_the_fold_owns_the_sync_selector_and_takes_ten_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, d1_sync_module.selector_count, 1);
    CHECK(test, strcmp(d1_sync_module.selectors[0].name, "d1.sync") == 0);
    CHECK_EQ_U64(test, d1_sync_module.selectors[0].fold_count, 10);
    CHECK_EQ_U64(test, d1_sync_module.state_bytes, sizeof(d1_sync_state));
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_sync() != NULL && bench_venue() != NULL);
}

static void shape(int state) {
    if (state == STATE_QUIET) image.configured = 1;
    if (state == STATE_FLYING_TWO_MINUTES) image.left_s[D1_SYNC_COUNT_CALL] = 1;
    if (state == STATE_FLYING_TWO_MINUTES) image.fresh = 0;
    if (state == STATE_PUSHING) image.book[0] = (d1_sync_sent){.seq = BOOKED_SEQ, .change = BENCH_CHANGE, .open = 1};
    if (state == STATE_BACKING_OFF) image.left_s[D1_SYNC_COUNT_RETRY] = 100;
    if (state == STATE_NOT_CONFIGURED) image.not_configured = 1;
}

static bool enter(int state) {
    d1_arg_page page = bench_page_arg(0, D1_PAGE_GAPS_OK);
    d1_arg_change change = bench_change_arg(BENCH_CHANGE, 0);
    if (!d1_sync_bench_reset() || (state == STATE_QUIET && !d1_sync_bench_quiet())) return false;
    if ((state == STATE_FLYING || state == STATE_FLYING_TWO_MINUTES) && !bench_open_call(D1_OP_EVENTS, &page)) {
        return false;
    }
    if (state == STATE_PUSHING && !bench_open_call(D1_OP_PUSH, &change)) return false;
    image = *d1_sync_bench_sync();
    shape(state);
    return d1_sync_bench_preset(&image);
}

static evtest_rc feed(int input) {
    d1_done_change applied = bench_change_done(D1_DONE_APPLIED, BENCH_CHANGE);
    outcall_done done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, &applied);
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = BOOKED_SEQ, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLY, .origin_system = BENCH_SYSTEM};
    d1_sync_bench_at(input == INPUT_TICK_WITHOUT_TIME ? 0 : BENCH_NOW);
    if (input == INPUT_TICK_WITHOUT_TIME || input == INPUT_TICK) return d1_sync_bench_tick_deliver(0);
    if (input == INPUT_DONE_OTHER_CALL) done.call++;
    if (input == INPUT_DONE || input == INPUT_DONE_OTHER_CALL) {
        return d1_sync_bench_deliver(D1_OUTCALL_DONE, &done, sizeof done, false);
    }
    if (input == INPUT_REFUSAL_OTHER_SYSTEM) refusal.origin_system = BENCH_SYSTEM + 1;
    return d1_sync_bench_deliver(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, false);
}

static void t_every_cell_of_the_table_emits_what_it_should(ctest_t *test) {
    bool all = true;
    for (int state = 0; state < STATES; state++) {
        for (int input = 0; input < INPUTS; input++) {
            all = enter(state) && feed(input) == EVTEST_OK && all;
            all = all && d1_sync_bench_outputs() == expected_counts[state][input];
        }
    }
    CHECK(test, all);
}

static void t_no_cell_emits_more_than_two(ctest_t *test) {
    uint32_t most = 0;
    for (int state = 0; state < STATES; state++) {
        for (int input = 0; input < INPUTS; input++) {
            if (enter(state) && feed(input) == EVTEST_OK && d1_sync_bench_outputs() > most) most = d1_sync_bench_outputs();
        }
    }
    CHECK_EQ_U64(test, most, 2);
}

static void t_change_arg_copies_the_change_and_hashes_the_notes(ctest_t *test) {
    outside_venue_outbound outbound;
    d1_arg_change arg, want;
    memset(&outbound, 0, sizeof outbound);
    outbound.request = (outside_venue_request){.change = 12, .kind = RESERVATIONS_KIND_UPDATE, .party = 3,
                                               .fields = RESERVATIONS_CHANGE_TABLE | RESERVATIONS_CHANGE_NOTES,
                                               .texts = RESERVATIONS_TEXT_BIT_NOTES, .arrival_min = BENCH_ARRIVAL};
    memcpy(outbound.request.table, "C7", 2);
    d1_sync_bench_id(4, outbound.request.resv);
    outbound.text[RESERVATIONS_FIELD_NOTES - 1] = (core_str_t){.ptr = "foobar", .len = 6};
    want = (d1_arg_change){.change = 12, .rounds = 4, .kind = RESERVATIONS_KIND_UPDATE, .party = 3,
                           .fields = RESERVATIONS_CHANGE_TABLE | RESERVATIONS_CHANGE_NOTES,
                           .texts = RESERVATIONS_TEXT_BIT_NOTES, .arrival_min = BENCH_ARRIVAL,
                           .notes_hash = notes_hash_of_foobar};
    d1_sync_bench_id(4, want.resv);
    memcpy(want.table, "C7", 2);
    memset(&arg, 0xEE, sizeof arg);
    CHECK(test, d1_sync_change_arg(&outbound, 4, &arg));
    CHECK(test, memcmp(&arg, &want, sizeof want) == 0);
    CHECK(test, !d1_sync_change_arg(NULL, 0, &arg));
    CHECK(test, !d1_sync_change_arg(&outbound, 0, NULL));
}

static void t_pick_refuses_null_arguments(ctest_t *test) {
    d1_sync_clock clock = {.now_utc = BENCH_NOW, .step_s = 1};
    d1_started chosen;
    CHECK(test, d1_sync_bench_reset());
    CHECK(test, d1_sync_pick(d1_sync_bench_sync(), bench_venue(), &clock, &chosen));
    CHECK_EQ_U64(test, chosen.operation, D1_OP_RESV_CHANGED);
    CHECK(test, !d1_sync_pick(NULL, bench_venue(), &clock, &chosen));
    CHECK(test, !d1_sync_pick(d1_sync_bench_sync(), bench_venue(), NULL, &chosen));
    CHECK(test, !d1_sync_pick(d1_sync_bench_sync(), bench_venue(), &clock, NULL));
    CHECK(test, !d1_sync_pick(d1_sync_bench_sync(), NULL, &clock, &chosen));
}

CTEST_SUITE("d1_sync_layout", {"selector_sizes_and_offsets_are_pinned", t_selector_sizes_and_offsets_are_pinned},
            {"constants_match_the_contract", t_constants_match_the_contract},
            {"the_module_handles_eleven_kinds_and_reads_two_selectors",
             t_the_module_handles_eleven_kinds_and_reads_two_selectors},
            {"the_fold_owns_the_sync_selector_and_takes_ten_kinds",
             t_the_fold_owns_the_sync_selector_and_takes_ten_kinds},
            {"every_cell_of_the_table_emits_what_it_should", t_every_cell_of_the_table_emits_what_it_should},
            {"no_cell_emits_more_than_two", t_no_cell_emits_more_than_two},
            {"change_arg_copies_the_change_and_hashes_the_notes", t_change_arg_copies_the_change_and_hashes_the_notes},
            {"pick_refuses_null_arguments", t_pick_refuses_null_arguments})
