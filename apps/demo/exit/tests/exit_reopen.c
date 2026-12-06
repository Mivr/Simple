#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_reopen.h"

enum { REOPEN_TORN_BYTES = 40 };

typedef struct death_plan {
    uint32_t point;
    uint32_t seen;
    uint64_t fsyncs;
} death_plan;

static death_plan death;

static uint32_t clean_appends(void) {
    exit_reset();
    if (exit_clean_run() != EVHOST_IDLE) return 0;
    evhost_close(&exit_host);
    return exit_tearing.appends;
}

static void first_process_ends(exit_first_end end) {
    uint32_t appends = end == EXIT_FIRST_TORN ? clean_appends() : 0;
    exit_reset();
    if (appends > 1u) {
        exit_tear_arm(appends - 1u, (simfs_fault_t){SIMFS_FAULT_TORN_APPEND, REOPEN_TORN_BYTES},
                      (simfs_fault_t){SIMFS_FAULT_DIE, 2});
    }
    exit_first_process();
    (void)simfs_revive(&exit_fs);
    exit_process_died();
    exit_outlet.stand_ins = true;
}

static void die_at(uint64_t step) {
    simfs_fault_t die = {SIMFS_FAULT_DIE, step};
    if (step > 0) (void)simfs_fault(&exit_fs, &die);
}

void exit_reopen_first(exit_first_end end) {
    first_process_ends(end);
    exit_snapshot_take();
}

uint64_t exit_reopen_steps(void) {
    uint64_t before;
    exit_snapshot_restore();
    before = simfs_steps(&exit_fs);
    exit_middle_process(&(exit_crash_findings){0});
    return simfs_steps(&exit_fs) - before;
}

static bool stand_in_settles(uint32_t count, uint64_t answer_seq) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        uint32_t slot;
        if (record->type != RAWFILE_EVENT || record->system != DEMO_KIOSK || record->kind != DESK_ASK) continue;
        slot = exit_ask_payload(record).request - EXIT_STAND_IN_BASE;
        if (record->cause == 0 && slot < EXIT_STAND_IN_SLOTS && slot < exit_outlet.stand_in_count &&
            exit_outlet.stand_in_answer[slot] == answer_seq) {
            return true;
        }
    }
    return false;
}

uint32_t exit_unsettled(uint32_t count) {
    uint32_t unsettled = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool again = false;
        if (record->type != RAWFILE_EVENT || record->system != DEMO_KIOSK || record->kind != DESK_ANSWER) continue;
        (void)exit_deliveries_of(DEMO_KIOSK, record->seq, &again);
        if (again && !stand_in_settles(count, record->seq)) unsettled++;
    }
    return unsettled;
}

static bool middle_started(uint32_t count) {
    uint32_t opens = 0;
    bool started = false;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type == RAWFILE_OPEN) opens++;
        if (opens == 2u && record->type == RAWFILE_EVENT && record->kind == EV_KIND_STARTED) started = true;
    }
    return opens == 3u && started;
}

static void judge_final(exit_reopen_findings *found, uint32_t first_pushed) {
    uint32_t count = exit_walk();
    found->middle_stored = exit_stand_ins_stored(count, first_pushed, first_pushed + found->middle_pushed);
    found->middle_started = middle_started(count);
    found->unsettled = exit_unsettled(count);
}

void exit_reopen(uint64_t second, exit_reopen_findings *found) {
    memset(found, 0, sizeof *found);
    exit_snapshot_restore();
    die_at(second);
    exit_middle_process(&found->middle);
    found->middle_pushed = exit_outlet.stand_in_count;
    found->second_fired = exit_simfs_dead();
    (void)simfs_revive(&exit_fs);
    exit_process_died();
    exit_second_process(&found->last);
    judge_final(found, 0);
}

bool exit_limit_applies(const exit_reopen_findings *found) {
    return found->middle_started && found->middle_stored < found->middle_pushed;
}

static void die_here(void) {
    death.fsyncs = simfs_fsyncs(&exit_fs);
    exit_outlet.dead = true;
    die_at(1);
}

static void die_in_redelivery(const evhost_delivery *delivery) {
    (void)delivery;
    if (!exit_outlet.opening || exit_outlet.dead) return;
    death.seen++;
    if (death.seen == death.point) die_here();
}

uint32_t exit_redelivery_points(uint64_t first) {
    exit_twice_first(first);
    return exit_expect_redelivery();
}

static void middle_dies_in_redelivery(uint32_t point, exit_die_mode mode, exit_reopen_findings *found) {
    death = (death_plan){.point = point, .seen = 0, .fsyncs = 0};
    if (mode == EXIT_DIE_BEFORE_DELIVERY) exit_outlet.before = die_in_redelivery;
    if (mode == EXIT_DIE_AFTER_PUSH) exit_outlet.inside = die_in_redelivery;
    exit_middle_process(&found->middle);
    exit_outlet.before = NULL;
    exit_outlet.inside = NULL;
    found->middle_pushed = exit_outlet.stand_in_count;
    found->second_fired = exit_simfs_dead();
    found->fsyncs_after_death = simfs_fsyncs(&exit_fs) - death.fsyncs;
    found->middle_redelivered = mode == EXIT_DIE_AFTER_PUSH ? point : point - 1u;
    found->middle_wrong = exit_redelivery_prefix_mismatches(exit_outlet.process, found->middle_redelivered);
}

void exit_redelivery_death(uint32_t point, exit_die_mode mode, exit_reopen_findings *found) {
    memset(found, 0, sizeof *found);
    exit_snapshot_restore();
    exit_outlet.stand_ins = true;
    middle_dies_in_redelivery(point, mode, found);
    (void)simfs_revive(&exit_fs);
    exit_process_died();
    exit_second_process(&found->last);
    found->last_redelivery_wrong = exit_redelivery_mismatches(exit_outlet.process);
    judge_final(found, 0);
}
