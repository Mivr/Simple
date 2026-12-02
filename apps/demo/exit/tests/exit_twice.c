#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_twice.h"

bool exit_simfs_dead(void) {
    simfs_fault_t none = {SIMFS_FAULT_NONE, 0};
    return !simfs_fault(&exit_fs, &none);
}

static void die_at(uint64_t step) {
    simfs_fault_t die = {SIMFS_FAULT_DIE, step};
    if (step > 0) (void)simfs_fault(&exit_fs, &die);
}

void exit_twice_first(uint64_t first) {
    exit_reset();
    die_at(first);
    exit_first_process();
    (void)simfs_revive(&exit_fs);
    exit_process_died();
    exit_snapshot_take();
}

uint64_t exit_twice_open_steps(void) {
    uint64_t before;
    exit_snapshot_restore();
    before = simfs_steps(&exit_fs);
    if (exit_open_app(&demo_application, NULL) != EVHOST_OK) return UINT64_MAX;
    evhost_close(&exit_host);
    return simfs_steps(&exit_fs) - before;
}

void exit_twice_second(uint64_t second, exit_twice_findings *found) {
    memset(found, 0, sizeof *found);
    exit_snapshot_restore();
    die_at(second);
    exit_middle_process(&found->middle);
    found->second_fired = exit_simfs_dead();
    (void)simfs_revive(&exit_fs);
    exit_process_died();
    exit_second_process(&found->last);
}

bool exit_middle_sound(const exit_twice_findings *found) {
    const exit_crash_findings *middle = &found->middle;
    if (!middle->reopened) return found->second_fired;
    return middle->replayed == EVREPLAY_SAME && middle->replay_states_differ == 0 && middle->reopen_states_differ == 0;
}
