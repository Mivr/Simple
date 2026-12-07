#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/crash_steps.h"

enum { TORN_NEAR = 8, TORN_COMMIT_BYTES = 40 };

static exit_crash_findings findings;

void crash_expect_sound(ctest_t *test, const exit_crash_findings *found) {
    CHECK(test, found->reopened);
    CHECK_EQ_I64(test, found->replayed, EVREPLAY_SAME);
    CHECK_EQ_U64(test, found->replay_states_differ, 0);
    CHECK_EQ_U64(test, found->reopen_states_differ, 0);
    CHECK_EQ_U64(test, found->final_states_differ, 0);
    CHECK_EQ_U64(test, found->totals_differ, 0);
    CHECK_EQ_U64(test, found->requests_missing, 0);
    CHECK_EQ_U64(test, found->answers.not_once, 0);
    CHECK_EQ_U64(test, found->answers.undelivered, 0);
    CHECK_EQ_U64(test, found->answers.orphans, 0);
    CHECK_EQ_U64(test, found->deliveries.missing, 0);
    CHECK_EQ_U64(test, found->deliveries.unsynced, 0);
    CHECK_EQ_U64(test, found->deliveries.early, 0);
    CHECK_EQ_U64(test, found->deliveries.doubled, 0);
    CHECK_EQ_U64(test, found->deliveries.again_wrong, 0);
    CHECK_EQ_U64(test, found->deliveries.undelivered, 0);
    CHECK_EQ_U64(test, found->deliveries.effects_twice, 0);
    CHECK_EQ_U64(test, found->links.mismatched, 0);
    CHECK_EQ_U64(test, found->links.pending, 0);
    CHECK_EQ_U64(test, found->links.route_counts_off, 0);
}

typedef struct step_range {
    uint64_t first;
    uint64_t last;
} step_range;

static step_range range_of(uint64_t steps, uint32_t part, uint32_t parts) {
    step_range range = {.first = steps * part / parts + 1u, .last = steps * (part + 1u) / parts};
    return range;
}

void crash_points(ctest_t *test, uint32_t part, uint32_t parts) {
    uint64_t steps = exit_clean_steps();
    step_range range = range_of(steps, part, parts);
    uint32_t unsound = 0;
    CHECK(test, steps >= 100 && steps <= 400);
    for (uint64_t step = range.first; step <= range.last; step++) {
        exit_reset();
        CHECK(test, simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        exit_first_process();
        CHECK(test, simfs_revive(&exit_fs));
        exit_process_died();
        exit_second_process(&findings);
        if (!exit_crash_sound(&findings)) unsound++;
        crash_expect_sound(test, &findings);
    }
    CHECK_EQ_U64(test, unsound, 0);
}

static bool stand_in_after_start(uint32_t position) {
    for (uint32_t index = position; index > 0; index--) {
        const exit_record *record = &exit_records[index - 1u];
        if (record->type == RAWFILE_OPEN) return false;
        if (record->system == DEMO_KIOSK && record->type == RAWFILE_EVENT && record->kind == EV_KIND_STARTED) return true;
    }
    return false;
}

uint32_t crash_stand_ins_early(uint32_t count, uint32_t *stand_ins) {
    uint32_t early = 0;
    *stand_ins = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool ask = record->type == RAWFILE_EVENT && record->system == DEMO_KIOSK && record->kind == DESK_ASK;
        if (!ask || exit_ask_payload(record).request < EXIT_STAND_IN_BASE) continue;
        (*stand_ins)++;
        if (!stand_in_after_start(index)) early++;
    }
    return early;
}

static void redelivery_second_process(ctest_t *test, uint32_t *r22_cases) {
    exit_answer_check answers;
    exit_delivery_check deliveries;
    uint32_t stand_ins = 0;
    uint32_t count;
    (void)exit_expect_redelivery();
    if (exit_expected_already_delivered() > 0) (*r22_cases)++;
    exit_outlet.stand_ins = true;
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_redelivery_mismatches(exit_outlet.process), 0);
    CHECK_EQ_U64(test, exit_outlet.stand_in_failures, 0);
    CHECK_EQ_U64(test, exit_outlet.silent_inside, 0);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    count = exit_walk();
    CHECK_EQ_U64(test, crash_stand_ins_early(count, &stand_ins), 0);
    CHECK_EQ_U64(test, stand_ins, exit_outlet.stand_in_count);
    CHECK_EQ_U64(test, exit_outlet.unknowns, exit_outlet.stand_in_count);
    exit_check_deliveries(count, &deliveries);
    CHECK(test, exit_deliveries_sound(&deliveries));
    exit_check_answers(count, &answers);
    CHECK_EQ_U64(test, answers.not_once + answers.undelivered + answers.orphans, 0);
    evhost_close(&exit_host);
}

void redelivery_points(ctest_t *test, uint32_t part, uint32_t parts) {
    uint64_t steps = exit_clean_steps();
    step_range range = range_of(steps, part, parts);
    uint32_t r22_cases = 0;
    uint32_t unknowns = 0;
    for (uint64_t step = range.first; step <= range.last; step++) {
        exit_reset();
        CHECK(test, simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        exit_first_process();
        CHECK(test, simfs_revive(&exit_fs));
        exit_process_died();
        redelivery_second_process(test, &r22_cases);
        unknowns += exit_outlet.unknowns;
    }
    CHECK(test, r22_cases > 0);
    CHECK(test, unknowns > 0);
}

static bool near_boundary(const exit_group_layout *layout, uint32_t from, uint32_t upto, uint32_t bytes) {
    for (uint32_t index = from; index < upto; index++) {
        uint32_t boundary = layout->boundaries[index];
        if (bytes + TORN_NEAR >= boundary && bytes <= boundary + TORN_NEAR) return true;
    }
    return false;
}

static bool torn_once(const exit_group_layout *layout, bool commit, uint32_t bytes) {
    uint32_t append = commit ? layout->commit_append : layout->records_append;
    exit_reset();
    exit_tear_arm(append, (simfs_fault_t){SIMFS_FAULT_TORN_APPEND, bytes}, (simfs_fault_t){SIMFS_FAULT_DIE, 2});
    exit_first_process();
    if (!simfs_revive(&exit_fs)) return false;
    exit_process_died();
    exit_second_process(&findings);
    return findings.torn_bytes == (commit ? (uint64_t)layout->records_bytes + bytes : bytes);
}

static void torn_range(ctest_t *test, const exit_group_layout *layout, bool head, uint32_t *tears) {
    uint32_t split = layout->boundary_count / 2u;
    uint32_t split_at = layout->boundaries[split];
    for (uint32_t bytes = 0; bytes < layout->records_bytes; bytes++) {
        bool in_head = bytes < split_at;
        bool near = near_boundary(layout, 0, layout->boundary_count, bytes) || bytes + TORN_NEAR >= layout->records_bytes;
        if (!near || in_head != head) continue;
        CHECK(test, torn_once(layout, false, bytes));
        crash_expect_sound(test, &findings);
        (*tears)++;
    }
}

void torn_group(ctest_t *test, uint32_t step_group, bool head) {
    static exit_group_layout layout;
    uint32_t tears = 0;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    CHECK(test, exit_step_group_layout(step_group, &layout));
    torn_range(test, &layout, head, &tears);
    for (uint32_t bytes = 0; !head && bytes < TORN_COMMIT_BYTES; bytes++) {
        CHECK(test, torn_once(&layout, true, bytes));
        crash_expect_sound(test, &findings);
        tears++;
    }
    CHECK(test, tears > 0);
}
