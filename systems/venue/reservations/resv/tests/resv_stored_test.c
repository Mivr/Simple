#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_book preset;
static resv_book before;

static const bench_texts called = {{NULL, NULL, NULL, NULL, "Guest called"}};

static bool put_preset(void) {
    return evtest_kit_preset(resv_bench_kit(), "reservations.book", &preset, sizeof preset) == EVTEST_OK;
}

static void keep_before(void) {
    memcpy(&before, resv_bench_book(), sizeof before);
}

static bool same_as_before(void) {
    static resv_book now;
    memcpy(&now, resv_bench_book(), sizeof now);
    now.wake_s = before.wake_s;
    return memcmp(&before, &now, sizeof before) == 0;
}

static uint32_t ask_cancel(unsigned resv, const bench_texts *texts) {
    resv_request request = bench_cancel(resv);
    return bench_ask(&request, texts);
}

static void t_a_refused_tick_fails_the_same_changes_at_the_next_tick(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    CHECK_EQ_U64(test, bench_seed_row(2, 1, "booth-2"), 1);
    CHECK_EQ_U64(test, ask_cancel(1, NULL), 1);
    CHECK_EQ_U64(test, ask_cancel(2, NULL), 2);
    keep_before();
    bench_refuse_on(RESERVATIONS_FAILED);
    CHECK_EQ_U64(test, resv_bench_tick(), 1000);
    CHECK_EQ_U64(test, evtest_kit_refusal(resv_bench_kit()).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK(test, same_as_before());
    bench_refuse_on(0);
    CHECK_EQ_U64(test, resv_bench_tick(), 2);
    CHECK_EQ_U64(test, bench_outcome(0).change, 1);
    CHECK_EQ_U64(test, bench_outcome(1).change, 2);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 2)->state, RESV_ENTRY_FAILED);
}

static void fill_preset(uint8_t entry_state) {
    memset(&preset, 0, sizeof preset);
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        preset.records[index].core = (resv_core){.party = 2, .status = RESERVATIONS_STATUS_ACTIVE};
        bench_id(preset.records[index].core.reservation, index + 1u);
        preset.records[index].flags = RESV_RECORD_USED | RESV_RECORD_SEEN;
    }
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        preset.entries[index].request = bench_update(index + 1u, RESERVATIONS_CHANGE_PARTY, NULL, 3);
        preset.entries[index].request.change = index + 1u;
        preset.entries[index].state = entry_state;
    }
    preset.n_records = RESV_RECORDS_CAP;
    preset.last_change = RESV_ENTRIES_CAP;
}

static bool fold_past_the_arrays(void) {
    reservations_core core = resv_bench_core(RESV_RECORDS_CAP + 1, 1, "booth-1", 4);
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 6);
    reservations_removal gone;
    request.change = RESV_ENTRIES_CAP + 1;
    bench_event_id(request.event, 1);
    bench_id(gone.reservation, RESV_RECORDS_CAP + 2);
    return bench_fold_set(&core, NULL) == EVTEST_OK && bench_fold_requested(&request, NULL, true) == EVTEST_OK &&
           bench_fold_stored(RESERVATIONS_REMOVED, &gone, sizeof gone) == EVTEST_OK;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fill_preset(RESV_ENTRY_WAITING);
    CHECK(test, put_preset());
    CHECK(test, fold_past_the_arrays());
    preset.n_dropped = 2;
    preset.wake_s = 1;
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof preset, &preset, sizeof preset);
}

static void t_stored_change_index_past_the_array_changes_nothing(ctest_t *test) {
    CHECK(test, resv_bench_open());
    fill_preset(RESV_ENTRY_FAILED + 1);
    preset.records[0].flags = 0xFF;
    preset.used = RESV_POOL_BYTES + 1;
    CHECK(test, put_preset());
    keep_before();
    CHECK_EQ_U64(test, bench_apply(1), 0);
    CHECK_EQ_U64(test, bench_fail(1, "website: busy"), 0);
    CHECK_EQ_U64(test, resv_bench_tick(), 0);
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_NAME).len, 0);
    CHECK(test, resv_next_outbound(resv_bench_book(), &(resv_outbound){0}) == false);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK(test, same_as_before());
}

static uint8_t refusal_in(uint32_t outputs) {
    if (outputs > 100) return BENCH_NO_OUTPUT;
    for (uint32_t index = 0; index < outputs; index++) {
        if (resv_bench_kind(index) == RESERVATIONS_REJECTED) return resv_bench_reason(index);
    }
    return BENCH_NO_OUTPUT;
}

static void t_put_on_a_stored_record_count_past_the_limit_is_refused(ctest_t *test) {
    reservations_core core = resv_bench_core(2, 1, "booth-2", 4);
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    memcpy(&preset, resv_bench_book(), sizeof preset);
    preset.n_records = UINT32_MAX;
    CHECK(test, put_preset());
    CHECK_EQ_U64(test, refusal_in(resv_bench_put(&core, NULL)), RESERVATIONS_REJECT_FULL);
    core = resv_bench_core(1, 1, "booth-1", 5);
    CHECK_EQ_U64(test, resv_bench_put(&core, NULL), 2);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_SET);
    CHECK_EQ_U64(test, resv_bench_kind(1), RESERVATIONS_CHANGED_OUTSIDE);
}

static void t_put_text_on_a_stored_pool_use_past_the_limit_is_refused(ctest_t *test) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts texts = {{"Mira Example", NULL, NULL, NULL, NULL}};
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, resv_bench_put(&core, NULL), 1);
    memcpy(&preset, resv_bench_book(), sizeof preset);
    preset.used = RESV_POOL_BYTES + 1;
    CHECK(test, put_preset());
    core.texts = RESERVATIONS_TEXT_BIT_NAME;
    CHECK_EQ_U64(test, refusal_in(resv_bench_put(&core, &texts)), RESERVATIONS_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, resv_bench_rejected(1).field, RESERVATIONS_FIELD_NAME);
    preset.used = UINT32_MAX;
    CHECK(test, put_preset());
    CHECK_EQ_U64(test, refusal_in(resv_bench_put(&core, &texts)), RESERVATIONS_REJECT_TEXTS_FULL);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    resv_request request = bench_cancel(1);
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    CHECK_EQ_U64(test, bench_seed_row(2, 1, "booth-2"), 1);
    CHECK_EQ_U64(test, bench_ask(&request, &called), 1);
    request = bench_cancel(2);
    request.at_utc = BENCH_NOW - 3600;
    CHECK_EQ_U64(test, bench_ask(&request, &called), 2);
    CHECK_EQ_I64(test, resv_entry_of(resv_bench_book(), 2)->request.at_utc, BENCH_NOW - 3600);
    CHECK_EQ_I64(test, resv_bench_step_at(RESERVATIONS_APPLY, &(reservations_outcome){.change = 2}, 72,
                                     bench_time_us(BENCH_NOW - 7200)),
                 EVTEST_OK);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_APPLIED);
    CHECK_EQ_I64(test, bench_mirror(2)->cancelled_utc, BENCH_NOW - 3600);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    resv_request request = resv_bench_book_request(1, "booth-3", 2, 0);
    CHECK(test, resv_bench_open());
    request.at_utc = INT64_MIN;
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_I64(test, resv_entry_of(resv_bench_book(), 1)->request.at_utc, 0);
    CHECK_EQ_I64(test, resv_bench_step_at(RESERVATIONS_APPLY, &(reservations_outcome){.change = 1}, 72, INT64_MIN),
                 EVTEST_OK);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_APPLIED);
    CHECK_EQ_I64(test, bench_mirror(BENCH_BOOKING_BASE + 1)->core.created_utc, 0);
    request = bench_cancel(BENCH_BOOKING_BASE + 1);
    request.at_utc = INT64_MIN;
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 2);
    CHECK_EQ_I64(test, resv_bench_step_at(RESERVATIONS_CLOCK_TICK, &(clock_tick){0}, sizeof(clock_tick), INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_FAILED);
}

static bool fold_run(void) {
    bench_texts texts = {{"Mira Example", NULL, NULL, "Window seat", NULL}};
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    reservations_removal gone;
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES;
    if (resv_bench_put(&core, &texts) != 1 || bench_seed_row(2, 1, "booth-2") != 1) return false;
    if (bench_seed_row(3, 1, "booth-3") != 1 || ask_cancel(1, &called) != 1 || ask_cancel(2, NULL) != 2) return false;
    if (ask_cancel(3, &called) != 3 || bench_apply(1) != 1 || resv_bench_tick() != 1) return false;
    bench_id(gone.reservation, 3);
    return bench_send(RESERVATIONS_DROP, &gone, sizeof gone) == 1 && bench_fail(3, "website: gone") == 1;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK(test, fold_run());
    keep_before();
    CHECK(test, resv_bench_refold());
    CHECK(test, same_as_before());
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 2);
    CHECK_EQ_U64(test, bench_mirror(1)->core.status, RESERVATIONS_STATUS_CANCELLED);
}

CTEST_SUITE("resv_stored",
            {"a_refused_tick_fails_the_same_changes_at_the_next_tick",
             t_a_refused_tick_fails_the_same_changes_at_the_next_tick},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"stored_change_index_past_the_array_changes_nothing", t_stored_change_index_past_the_array_changes_nothing},
            {"put_on_a_stored_record_count_past_the_limit_is_refused",
             t_put_on_a_stored_record_count_past_the_limit_is_refused},
            {"put_text_on_a_stored_pool_use_past_the_limit_is_refused",
             t_put_text_on_a_stored_pool_use_past_the_limit_is_refused},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
