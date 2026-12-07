#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

static uint8_t key_reason(uint16_t kind, unsigned event, uint8_t position, uint8_t slot) {
    staff_shift_key key = assign_bench_key(event, position, slot);
    if (bench_send_key(kind, &key) != EVTEST_OK) return 0xFE;
    return assign_bench_reason();
}

static uint8_t direct_key_reason(uint16_t kind, const staff_shift_key *key) {
    static direct_sink sink;
    direct_call call = {.kind = kind, .payload = key, .payload_bytes = sizeof *key,
                        .world = {assign_bench_roster(), bench_reader().calendar, bench_people()}};
    staff_answered_shifts answered;
    direct_run(&call, &sink);
    if (sink.commits != 2) return 0xFE;
    memcpy(&answered, sink.bytes[1], sizeof answered);
    return answered.reason;
}

static void t_unassign_opens_the_shift_and_then_changes_nothing(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_unassign(1, BENCH_BARMAN, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 2);
    CHECK_EQ_U64(test, bench_row_at(0).person, 0);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_answer_person(1), BENCH_ALEX);
    CHECK_EQ_U64(test, bench_person_on(1, BENCH_BARMAN, 1), 0);
    CHECK_EQ_I64(test, bench_unassign(1, BENCH_BARMAN, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_I64(test, bench_unassign(1, BENCH_HOST, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_answer_tool(0), STAFF_TOOL_UNASSIGN_SHIFT);
}

static void t_unassign_rejects_in_check_order(ctest_t *test) {
    staff_shift_key key = assign_bench_key(1, BENCH_BARMAN, 1);
    CHECK(test, assign_bench_scene());
    key.reserved[0] = 1;
    CHECK_EQ_I64(test, bench_send_key(STAFF_SHIFTS_UNASSIGN, &key), EVTEST_INVALID);
    CHECK_EQ_U64(test, direct_key_reason(STAFF_SHIFTS_UNASSIGN, &key), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_UNASSIGN, 1, BENCH_BARMAN, 0), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_UNASSIGN, 1, 0, 1), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_UNASSIGN, 9, BENCH_BARMAN, 1), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_UNASSIGN, 1, BENCH_BARMAN, 3), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_U64(test, assign_bench_refusal(0).command, STAFF_SHIFT_COMMAND_UNASSIGN);
    CHECK_EQ_U64(test, assign_bench_refusal(0).slot, 3);
}

static void t_remove_of_a_default_shift_leaves_a_tombstone(ctest_t *test) {
    static shifts_shift shown[SHIFTS_PER_EVENT];
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_remove(1, BENCH_BARMAN, 2), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_SET);
    CHECK_EQ_U64(test, bench_row_at(0).flags, STAFF_ROW_REMOVED);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, assign_bench_view(1, shown, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(test, shown[0].slot, 1);
    CHECK_EQ_U64(test, shown[1].position, BENCH_HOST);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 1, BENCH_BARMAN, 2), STAFF_SHIFT_REASON_NO_SHIFT);
}

static void t_remove_of_an_added_shift_drops_its_row_and_frees_the_entry(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_DOOR, 0), EVTEST_OK);
    CHECK(test, assign_bench_entry(2) != NULL);
    CHECK_EQ_I64(test, assign_bench_remove(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(test, bench_answer_outcome(1), STAFF_OUTCOME_CHANGED);
    CHECK(test, assign_bench_entry(2) == NULL);
    CHECK_EQ_U64(test, assign_bench_roster()->n_events, 0);
}

static void t_remove_rejects_in_check_order(ctest_t *test) {
    staff_shift_key key = assign_bench_key(1, BENCH_BARMAN, 1);
    CHECK(test, assign_bench_scene());
    key.reserved[1] = 1;
    CHECK_EQ_U64(test, direct_key_reason(STAFF_SHIFTS_REMOVE, &key), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 1, BENCH_BARMAN, 0), STAFF_SHIFT_REASON_MALFORMED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 9, BENCH_BARMAN, 1), STAFF_SHIFT_REASON_NO_EVENT);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 1, BENCH_DOOR, 1), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK_EQ_I64(test, bench_assign(1, BENCH_BARMAN, 1, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 1, BENCH_BARMAN, 1), STAFF_SHIFT_REASON_TAKEN);
    CHECK_EQ_U64(test, assign_bench_refusal(0).person, BENCH_ALEX);
    CHECK_EQ_U64(test, assign_bench_refusal(0).command, STAFF_SHIFT_COMMAND_REMOVE);
    CHECK_EQ_U64(test, bench_answer_person(1), BENCH_ALEX);
}

static void t_unassign_and_remove_repeated_change_nothing_more(ctest_t *test) {
    CHECK(test, assign_bench_scene());
    CHECK_EQ_I64(test, assign_bench_add(2, BENCH_DOOR, BENCH_ALEX), EVTEST_OK);
    CHECK_EQ_I64(test, bench_unassign(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_unassign(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_count(), 1);
    CHECK_EQ_U64(test, assign_bench_outcome(), STAFF_OUTCOME_UNCHANGED);
    CHECK_EQ_I64(test, assign_bench_remove(2, BENCH_DOOR, 1), EVTEST_OK);
    CHECK_EQ_U64(test, assign_bench_kind(0), STAFF_SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(test, key_reason(STAFF_SHIFTS_REMOVE, 2, BENCH_DOOR, 1), STAFF_SHIFT_REASON_NO_SHIFT);
    CHECK(test, assign_bench_entry(2) == NULL);
}

CTEST_SUITE("assign_keys",
    {"unassign_opens_the_shift_and_then_changes_nothing", t_unassign_opens_the_shift_and_then_changes_nothing},
    {"unassign_rejects_in_check_order", t_unassign_rejects_in_check_order},
    {"remove_of_a_default_shift_leaves_a_tombstone", t_remove_of_a_default_shift_leaves_a_tombstone},
    {"remove_of_an_added_shift_drops_its_row_and_frees_the_entry",
     t_remove_of_an_added_shift_drops_its_row_and_frees_the_entry},
    {"remove_rejects_in_check_order", t_remove_rejects_in_check_order},
    {"unassign_and_remove_repeated_change_nothing_more", t_unassign_and_remove_repeated_change_nothing_more})
