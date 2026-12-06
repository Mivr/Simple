#ifndef APPS_DEMO_EXIT_TESTS_EXIT_DAMAGE_H
#define APPS_DEMO_EXIT_TESTS_EXIT_DAMAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_crash.h"

enum { EXIT_DAMAGE_CASES = 512, EXIT_NO_SEAL = 0, EXIT_SEAL_RECORD = 1, EXIT_SEAL_HEADER = 2 };

typedef enum exit_damage_answer { EXIT_REFUSED = 0, EXIT_OPENS, EXIT_CUT } exit_damage_answer;

typedef struct exit_damage {
    uint64_t offset;
    uint8_t flip;
    uint8_t seal;
    uint64_t record_at;
    uint32_t record_bytes;
} exit_damage;

typedef struct exit_damage_expect {
    exit_damage_answer answer;
    evhost_rc host;
    evreplay_rc replay;
    uint64_t replay_offset;
    uint64_t torn_bytes;
} exit_damage_expect;

typedef struct exit_damage_case {
    exit_damage damage;
    exit_damage_expect expect;
} exit_damage_case;

typedef struct exit_damage_findings {
    evhost_rc host;
    evreplay_rc replay;
    uint64_t replay_offset;
    uint64_t replay_torn;
    uint64_t host_torn;
    bool file_unchanged;
    bool steps_unchanged;
    bool poisoned;
    bool state_shown;
    bool refusal_stable;
    uint32_t delivered;
    uint32_t states_differ;
} exit_damage_findings;

typedef struct exit_group {
    uint64_t start;
    uint64_t commit;
    uint32_t first;
    uint32_t records;
    bool stepped;
} exit_group;

typedef struct exit_base {
    uint64_t size;
    uint32_t record_count;
    uint32_t group_count;
    exit_group groups[EXIT_RECORDS];
} exit_base;

extern exit_base exit_damage_base;
extern exit_record exit_base_records[EXIT_RECORDS];

bool exit_damage_prepare(void);
uint32_t exit_step_group(uint32_t which);
uint32_t exit_last_group(void);
uint32_t exit_record_of(uint32_t group, uint32_t which);
uint64_t exit_head_at(const exit_record *record);
void exit_damage_run(const exit_damage *damage, exit_damage_findings *found);
uint32_t exit_damage_judge(const exit_damage_expect *expect, const exit_damage_findings *found);
bool exit_file_equals_damaged(void);
uint8_t exit_byte_of_base(uint64_t offset);

#endif
