#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { STEP_SEQ = 43, FLIP = 0x10, STRIDE = 7, SPOTS = 6, LARGE_DEEP = 6 * 1024 * 1024 + 1 };

static lab_kit *watching_open(const bulk_layout *layout) {
    lab_kit *kit = bulk_open(layout);
    kit->watch = true;
    return kit;
}

static bulk_write write_at(uint16_t state, uint32_t offset) {
    return (bulk_write){.state = state, .offset = offset, .mask = FLIP};
}

static evstep_rc run_with(lab_kit *kit, bulk_writer writer, bulk_write write) {
    bulk_prepare(kit, STEP_SEQ);
    bulk_arm(writer, &write);
    return kit_run(kit);
}

static bool refused_naming(lab_kit *kit, bulk_writer writer, bulk_write write, uint16_t instance) {
    return bulk_refused_by(kit, run_with(kit, writer, write), instance);
}

static bool refused_at_all(lab_kit *kit, bulk_writer writer, bulk_write write) {
    evstep_rc result = run_with(kit, writer, write);
    return result == EVSTEP_REFUSED && kit->result.reason == EV_REFUSED_STATE_CHANGED && kit_refused_cleanly(kit);
}

static uint32_t spots_of(uint32_t count, uint32_t *spots) {
    uint32_t candidates[SPOTS] = {0, 159, BULK_PAGE - 1u, BULK_PAGE, BULK_PAGE + 1u, count - 1u};
    uint32_t taken = 0;
    for (uint32_t index = 0; index < SPOTS; index++) {
        if (candidates[index] < count) spots[taken++] = candidates[index];
    }
    return taken;
}

static uint32_t missed_naming(lab_kit *kit, bulk_writer writer, uint16_t state, uint16_t instance) {
    uint32_t spots[SPOTS];
    uint32_t count = spots_of(bulk_small.states[state].count, spots);
    uint32_t missed = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (!refused_naming(kit, writer, write_at(state, spots[index]), instance)) missed++;
    }
    return missed;
}

static bool owned(uint16_t state, uint32_t offset) {
    return state == BULK_KEEP_STATE && offset >= BULK_OWNED_AT && offset < BULK_OWNED_AT + BULK_OWNED_BYTES;
}

static uint32_t missed_every(lab_kit *kit, bulk_writer writer, uint16_t state, uint32_t stride) {
    uint32_t missed = 0;
    for (uint32_t offset = 0; offset < bulk_small.states[state].count; offset += stride) {
        if (!owned(state, offset) && !refused_at_all(kit, writer, write_at(state, offset))) missed++;
    }
    return missed;
}

static void t_a_fold_writing_another_folds_state_is_refused_naming_that_fold(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_U64(test, missed_naming(kit, BULK_BY_FOLD, BULK_LATE_STATE, BULK_KEEP_INSTANCE), 0);
}

static void t_a_fold_writing_beside_its_own_bytes_is_refused_naming_it(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    bulk_write past = write_at(BULK_KEEP_STATE, BULK_OWNED_AT + BULK_OWNED_BYTES);
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, write_at(BULK_KEEP_STATE, BULK_OWNED_AT - 1u), BULK_KEEP_INSTANCE));
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, past, BULK_KEEP_INSTANCE));
}

static void t_a_stray_write_outside_all_fold_states_is_refused_at_the_step(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    uint32_t last = bulk_small.states[BULK_KEEP_STATE].count - 1u;
    CHECK_EQ_U64(test, missed_naming(kit, BULK_BY_FOLD, BULK_FAR_STATE, EV_NO_INSTANCE), 0);
    CHECK_EQ_U64(test, missed_naming(kit, BULK_BY_HANDLER, BULK_FAR_STATE, EV_NO_INSTANCE), 0);
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, write_at(BULK_KEEP_STATE, 0), EV_NO_INSTANCE));
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, write_at(BULK_KEEP_STATE, last), EV_NO_INSTANCE));
}

static void t_a_handler_writing_a_later_folds_state_is_refused_at_the_step(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    CHECK_EQ_U64(test, missed_naming(kit, BULK_BY_HANDLER, BULK_LATE_STATE, EV_NO_INSTANCE), 0);
    for (uint32_t index = 0; index < BULK_OWNED_BYTES; index++) {
        bulk_write owned_byte = write_at(BULK_KEEP_STATE, BULK_OWNED_AT + index);
        CHECK(test, refused_naming(kit, BULK_BY_HANDLER, owned_byte, EV_NO_INSTANCE));
    }
}

static void t_a_write_into_any_byte_is_refused(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    CHECK_EQ_U64(test, missed_every(kit, BULK_BY_HANDLER, BULK_FAR_STATE, 1), 0);
    CHECK_EQ_U64(test, missed_every(kit, BULK_BY_FOLD, BULK_KEEP_STATE, STRIDE), 0);
    CHECK_EQ_U64(test, missed_every(kit, BULK_BY_FOLD, BULK_LATE_STATE, STRIDE), 0);
}

static void t_a_fold_writing_its_own_bytes_is_not_refused(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    for (uint32_t index = 0; index < BULK_OWNED_BYTES; index++) {
        CHECK_EQ_U64(test, run_with(kit, BULK_BY_FOLD, write_at(BULK_KEEP_STATE, BULK_OWNED_AT + index)), EVSTEP_DONE);
        CHECK_EQ_U64(test, kit->result.records, 1);
    }
}

static void t_a_deep_stray_write_in_a_large_state_is_refused_naming_the_step(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_large);
    uint32_t far_last = bulk_large.states[BULK_FAR_STATE].count - 1u;
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    CHECK(test, refused_naming(kit, BULK_BY_HANDLER, write_at(BULK_FAR_STATE, far_last), EV_NO_INSTANCE));
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, write_at(BULK_FAR_STATE, LARGE_DEEP), EV_NO_INSTANCE));
    CHECK(test, refused_naming(kit, BULK_BY_FOLD, write_at(BULK_LATE_STATE, LARGE_DEEP), BULK_KEEP_INSTANCE));
    bulk_prepare(kit, STEP_SEQ);
    CHECK_EQ_U64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, bulk_large.states[BULK_KEEP_STATE].bytes[BULK_OWNED_AT], bulk_initial_byte(BULK_OWNED_AT) + 1u);
}

static void t_a_change_between_steps_is_refused_at_the_next_step(ctest_t *test) {
    lab_kit *kit = watching_open(&bulk_small);
    bulk_prepare(kit, STEP_SEQ);
    CHECK_EQ_U64(test, kit_run(kit), EVSTEP_DONE);
    kit->input.head.seq = kit->result.next_seq;
    CHECK_EQ_U64(test, kit_run(kit), EVSTEP_DONE);
    CHECK(test, kit->watching.known);
    bulk_small.states[BULK_FAR_STATE].bytes[BULK_PAGE] ^= FLIP;
    kit->input.head.seq = kit->result.next_seq;
    CHECK(test, bulk_refused_by(kit, kit_run(kit), EV_NO_INSTANCE));
    CHECK(test, !kit->watching.known);
}

CTEST_SUITE("evstep_watch",
            {"a_fold_writing_another_folds_state_is_refused_naming_that_fold",
             t_a_fold_writing_another_folds_state_is_refused_naming_that_fold},
            {"a_fold_writing_beside_its_own_bytes_is_refused_naming_it",
             t_a_fold_writing_beside_its_own_bytes_is_refused_naming_it},
            {"a_stray_write_outside_all_fold_states_is_refused_at_the_step",
             t_a_stray_write_outside_all_fold_states_is_refused_at_the_step},
            {"a_handler_writing_a_later_folds_state_is_refused_at_the_step",
             t_a_handler_writing_a_later_folds_state_is_refused_at_the_step},
            {"a_write_into_any_byte_is_refused", t_a_write_into_any_byte_is_refused},
            {"a_fold_writing_its_own_bytes_is_not_refused", t_a_fold_writing_its_own_bytes_is_not_refused},
            {"a_deep_stray_write_in_a_large_state_is_refused_naming_the_step",
             t_a_deep_stray_write_in_a_large_state_is_refused_naming_the_step},
            {"a_change_between_steps_is_refused_at_the_next_step",
             t_a_change_between_steps_is_refused_at_the_next_step})
