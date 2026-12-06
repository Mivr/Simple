#ifndef APPS_DEMO_EXIT_TESTS_EXIT_CRASH_H
#define APPS_DEMO_EXIT_TESTS_EXIT_CRASH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_check.h"

typedef struct exit_crash_findings {
    bool reopened;
    evreplay_rc replayed;
    uint32_t replay_states_differ;
    uint32_t reopen_states_differ;
    uint32_t final_states_differ;
    uint32_t totals_differ;
    uint32_t requests_missing;
    uint32_t repushed;
    uint32_t records;
    uint64_t torn_bytes;
    uint64_t redelivered;
    exit_answer_check answers;
    exit_delivery_check deliveries;
    exit_link_check links;
} exit_crash_findings;

typedef struct exit_group_layout {
    uint32_t records_append;
    uint32_t commit_append;
    uint32_t records_bytes;
    uint32_t boundaries[EXIT_RECORDS];
    uint32_t boundary_count;
} exit_group_layout;

typedef struct exit_failed_run {
    evhost_rc result;
    uint64_t synced_before;
    uint32_t delivered_before;
    uint64_t file_size;
    uint64_t steps_before;
    uint64_t steps_after;
} exit_failed_run;

evhost_rc exit_clean_run(void);
void exit_run_to_failure(exit_failed_run *failed);
uint64_t exit_clean_steps(void);
void exit_first_process(void);
void exit_second_process(exit_crash_findings *findings);
void exit_middle_process(exit_crash_findings *findings);
bool exit_crash_sound(const exit_crash_findings *findings);
uint32_t exit_repush(void);
uint32_t exit_stand_ins_stored(uint32_t count, uint32_t from, uint32_t upto);
bool exit_step_group_layout(uint32_t step_group, exit_group_layout *layout);
bool exit_last_step_group_outlets(uint32_t count, uint32_t *first, uint32_t *outlets);
uint32_t exit_expect_redelivery(void);
uint32_t exit_redelivery_mismatches(uint32_t process);
uint32_t exit_redelivery_prefix_mismatches(uint32_t process, uint32_t delivered);
uint32_t exit_expected_already_delivered(void);

#endif
