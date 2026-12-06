#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { STEP_SEQ = 41, FOLD_STRIDE = 7, FLIP = 0x10, SPOTS = 8 };

typedef struct bulk_culprit {
    bulk_writer writer;
    uint16_t instance;
} bulk_culprit;

static const bulk_culprit by_handler = {BULK_BY_HANDLER, BULK_HAND_INSTANCE};
static const bulk_culprit by_fold = {BULK_BY_FOLD, BULK_KEEP_INSTANCE};

static bool refused_for(lab_kit *kit, const bulk_culprit *culprit, uint16_t state, uint32_t offset) {
    bulk_write write = {.state = state, .offset = offset, .mask = FLIP};
    bulk_prepare(kit, STEP_SEQ);
    bulk_arm(culprit->writer, &write);
    return bulk_refused_by(kit, kit_run(kit), culprit->instance);
}

static uint32_t spots_of(const bulk_state *state, uint32_t *spots) {
    uint32_t last = state->count - 1u;
    uint32_t candidates[SPOTS] = {0, 159, BULK_PAGE - 1u, BULK_PAGE, BULK_PAGE + 1u, BULK_PAGE + 4000u, last - 4u,
                                  last};
    uint32_t count = 0;
    for (uint32_t index = 0; index < SPOTS; index++) {
        if (candidates[index] <= last) spots[count++] = candidates[index];
    }
    return count;
}

static uint32_t missed_spots(lab_kit *kit, const bulk_layout *layout, const bulk_culprit *culprit, uint16_t state) {
    uint32_t spots[SPOTS];
    uint32_t count = spots_of(&layout->states[state], spots);
    uint32_t missed = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (!refused_for(kit, culprit, state, spots[index])) missed++;
    }
    return missed;
}

static void t_a_stray_write_into_another_systems_state_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_U64(test, missed_spots(kit, &bulk_small, &by_handler, BULK_FAR_STATE), 0);
    CHECK_EQ_U64(test, missed_spots(kit, &bulk_small, &by_fold, BULK_FAR_STATE), 0);
}

static void t_a_stray_write_into_another_instance_of_its_system_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_U64(test, missed_spots(kit, &bulk_small, &by_handler, BULK_LATE_STATE), 0);
    CHECK_EQ_U64(test, missed_spots(kit, &bulk_small, &by_fold, BULK_LATE_STATE), 0);
}

static void t_a_fold_writing_past_its_owned_bytes_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    uint32_t last = bulk_small.states[BULK_KEEP_STATE].count - 1u;
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, BULK_OWNED_AT + BULK_OWNED_BYTES));
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, BULK_OWNED_AT - 1u));
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, last));
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, last - 4u));
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, 0));
}

static void t_a_handler_writing_the_bytes_a_fold_owns_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    for (uint32_t index = 0; index < BULK_OWNED_BYTES; index++) {
        CHECK(test, refused_for(kit, &by_handler, BULK_KEEP_STATE, BULK_OWNED_AT + index));
    }
}

static void t_a_fold_writing_its_own_bytes_is_not_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    for (uint32_t index = 0; index < BULK_OWNED_BYTES; index++) {
        bulk_write write = {.state = BULK_KEEP_STATE, .offset = BULK_OWNED_AT + index, .mask = FLIP};
        bulk_prepare(kit, STEP_SEQ);
        bulk_arm(BULK_BY_FOLD, &write);
        CHECK_EQ_U64(test, kit_run(kit), EVSTEP_DONE);
        CHECK_EQ_U64(test, kit->result.records, 1);
    }
}

static void t_a_write_undone_by_a_later_call_is_refused_at_the_first(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    bulk_write write = {.state = BULK_LATE_STATE, .offset = BULK_PAGE + 9u, .mask = FLIP};
    unsigned char before;
    bulk_prepare(kit, STEP_SEQ);
    before = bulk_small.states[BULK_LATE_STATE].bytes[write.offset];
    bulk_arm(BULK_BY_HANDLER, &write);
    bulk_arm(BULK_BY_FOLD, &write);
    CHECK(test, bulk_refused_by(kit, kit_run(kit), BULK_HAND_INSTANCE));
    CHECK_EQ_U64(test, bulk_small.states[BULK_LATE_STATE].bytes[write.offset], before ^ FLIP);
}

static uint32_t missed_every(lab_kit *kit, const bulk_culprit *culprit, uint16_t state, uint32_t stride) {
    const bulk_state *chosen = &bulk_small.states[state];
    uint32_t missed = 0;
    for (uint32_t offset = 0; offset < chosen->count; offset += stride) {
        if (state == BULK_KEEP_STATE && offset >= BULK_OWNED_AT && offset < BULK_OWNED_AT + BULK_OWNED_BYTES) continue;
        if (!refused_for(kit, culprit, state, offset)) missed++;
    }
    return missed;
}

static void t_a_write_into_any_byte_of_a_sparse_state_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    CHECK_EQ_U64(test, missed_every(kit, &by_handler, BULK_FAR_STATE, 1), 0);
    CHECK_EQ_U64(test, missed_every(kit, &by_fold, BULK_LATE_STATE, FOLD_STRIDE), 0);
    CHECK_EQ_U64(test, missed_every(kit, &by_fold, BULK_KEEP_STATE, FOLD_STRIDE), 0);
}

static void t_a_stray_write_deep_in_a_large_state_is_refused(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_large);
    uint32_t far_last = bulk_large.states[BULK_FAR_STATE].count - 1u;
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    CHECK(test, refused_for(kit, &by_handler, BULK_FAR_STATE, far_last));
    CHECK(test, refused_for(kit, &by_handler, BULK_LATE_STATE, 5u * 1024u * 1024u + 3u));
    CHECK(test, refused_for(kit, &by_fold, BULK_FAR_STATE, 6u * 1024u * 1024u + 1u));
    CHECK(test, refused_for(kit, &by_fold, BULK_KEEP_STATE, bulk_large.states[BULK_KEEP_STATE].count - 1u));
    bulk_prepare(kit, STEP_SEQ);
    CHECK_EQ_U64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, bulk_large.states[BULK_KEEP_STATE].bytes[BULK_OWNED_AT], bulk_initial_byte(BULK_OWNED_AT) + 1u);
}

CTEST_SUITE("evstep_bulk",
            {"a_stray_write_into_another_systems_state_is_refused",
             t_a_stray_write_into_another_systems_state_is_refused},
            {"a_stray_write_into_another_instance_of_its_system_is_refused",
             t_a_stray_write_into_another_instance_of_its_system_is_refused},
            {"a_fold_writing_past_its_owned_bytes_is_refused", t_a_fold_writing_past_its_owned_bytes_is_refused},
            {"a_handler_writing_the_bytes_a_fold_owns_is_refused", t_a_handler_writing_the_bytes_a_fold_owns_is_refused},
            {"a_fold_writing_its_own_bytes_is_not_refused", t_a_fold_writing_its_own_bytes_is_not_refused},
            {"a_write_undone_by_a_later_call_is_refused_at_the_first",
             t_a_write_undone_by_a_later_call_is_refused_at_the_first},
            {"a_write_into_any_byte_of_a_sparse_state_is_refused", t_a_write_into_any_byte_of_a_sparse_state_is_refused},
            {"a_stray_write_deep_in_a_large_state_is_refused", t_a_stray_write_deep_in_a_large_state_is_refused})
