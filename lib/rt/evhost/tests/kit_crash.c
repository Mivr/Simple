#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/crash.h"

typedef struct crash_input {
    uint16_t system;
    uint16_t act;
    uint64_t value;
} crash_input;

static evhost_config crash_config;
bool crash_links_in_group;

static const crash_input FIRST_INPUTS[] = {
    {FRONT, ACT_REPLY, 1}, {FRONT, ACT_EFFECT, 2}, {FRONT, ACT_ORDER, 3},
    {BACK, 0, 4},          {FRONT, ACT_ORDER, REFUSED_VALUE}, {FRONT, ACT_REFUSE, 6},
};

static const crash_input LAST_INPUTS[] = {{FRONT, ACT_EFFECT, 7}, {FRONT, ACT_REPLY, 8}};

static const crash_input SECOND_INPUTS[] = {
    {FRONT, ACT_ORDER, 9}, {FRONT, ACT_EFFECT, 10}, {BACK, 0, 11}, {FRONT, ACT_REPLY, 12},
};

static void push_all(const crash_input *inputs, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const crash_input *input = &inputs[index];
        if (input->system == BACK) (void)kit_job(input->value);
        if (input->system == FRONT) (void)kit_ask(input->value, input->act);
    }
}

void crash_first_process(void) {
    crash_config = kit_config(&pair_application);
    crash_config.links_in_group = crash_links_in_group;
    kit_outlet.push_unknown = true;
    (void)kit_open(&crash_config, NULL);
    push_all(FIRST_INPUTS, sizeof FIRST_INPUTS / sizeof FIRST_INPUTS[0]);
    (void)kit_drain(NULL);
    push_all(LAST_INPUTS, sizeof LAST_INPUTS / sizeof LAST_INPUTS[0]);
    (void)evhost_run(&kit_host, NULL);
    evhost_close(&kit_host);
    (void)kit_open(&crash_config, NULL);
    push_all(SECOND_INPUTS, sizeof SECOND_INPUTS / sizeof SECOND_INPUTS[0]);
    (void)kit_drain(NULL);
    evhost_close(&kit_host);
}

uint64_t crash_scenario_steps(void) {
    kit_reset();
    crash_first_process();
    return simfs_steps(&kit_fs);
}

static uint32_t find_record(uint32_t count, uint16_t system, uint64_t seq) {
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        if (stepped && record->system == system && record->seq == seq) return index;
    }
    return UINT32_MAX;
}

static bool delivered_before(uint32_t upto, uint16_t system, uint64_t seq, bool first_only) {
    for (uint32_t index = 0; index < upto && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->system != system || seen->seq != seq) continue;
        if (!first_only || !seen->again) return true;
    }
    return false;
}

static void check_deliveries(uint32_t count, crash_findings *findings) {
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        uint32_t found = find_record(count, seen->system, seen->seq);
        if (found == UINT32_MAX) {
            findings->missing++;
            continue;
        }
        if (kit_records[found].offset + kit_records[found].size > seen->synced_end) findings->unsynced++;
        if (seen->again || !delivered_before(index, seen->system, seen->seq, true)) continue;
        findings->doubled++;
        if (seen->system == FRONT && seen->kind == DESK_EFFECT) findings->effects_doubled++;
    }
}

static bool outlet_record(const kit_record *record) {
    const evplan_kind *kind;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return false;
    kind = evplan_kind_of(&kit_host.plan, record->system, record->kind);
    return kind != NULL && (kind->flags & EVPLAN_OUTLET) != 0;
}

static void check_outlets(uint32_t count, crash_findings *findings) {
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (!outlet_record(record)) continue;
        findings->outlets++;
        if (!delivered_before(kit_outlet.count, record->system, record->seq, false)) findings->undelivered++;
    }
}

static uint32_t receivers(uint32_t count, uint64_t offset) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (kit_records[index].type == RAWFILE_RECEIVED && kit_records[index].origin.offset == offset) found++;
    }
    return found;
}

static bool routed(const kit_record *record) {
    if (record->type != RAWFILE_EVENT) return false;
    if (record->system == FRONT) return record->kind == DESK_ORDER;
    return record->system == BACK && (record->kind == WORK_DONE || record->kind == EV_KIND_STEP_REFUSED);
}

static void check_links(uint32_t count, crash_findings *findings) {
    for (uint32_t index = 0; index < count; index++) {
        if (routed(&kit_records[index]) && receivers(count, kit_records[index].offset) != 1) findings->links_wrong++;
    }
}

static bool started_between(uint32_t from, uint32_t upto) {
    for (uint32_t index = upto; index > from; index--) {
        const kit_record *record = &kit_records[index - 1u];
        if (record->type == RAWFILE_OPEN) return false;
        if (record->type == RAWFILE_EVENT && record->system == FRONT && record->kind == EV_KIND_STARTED) return true;
    }
    return false;
}

static bool unknown_ask(const kit_record *record) {
    return record->system == FRONT && record->kind == DESK_ASK && record->value >= KIT_UNKNOWN_BASE;
}

static void check_unknowns(uint32_t count, crash_findings *findings) {
    for (uint32_t index = 0; index < count; index++) {
        if (!unknown_ask(&kit_records[index])) continue;
        if (!started_between(0, index)) findings->unknown_early++;
        for (uint32_t later = index + 1u; later < count; later++) {
            if (unknown_ask(&kit_records[later]) && kit_records[later].value == kit_records[index].value) {
                findings->unknown_twice++;
            }
        }
    }
}

void crash_second_process(crash_findings *findings) {
    uint32_t count;
    crash_config = kit_config(&pair_application);
    crash_config.links_in_group = crash_links_in_group;
    memset(findings, 0, sizeof *findings);
    findings->reopened = kit_open(&crash_config, NULL) == EVHOST_OK;
    (void)kit_drain(NULL);
    findings->states_match = kit_states_match();
    count = kit_walk();
    if (!findings->reopened || count == UINT32_MAX) return;
    findings->records = count;
    check_deliveries(count, findings);
    check_outlets(count, findings);
    check_links(count, findings);
    check_unknowns(count, findings);
    evhost_close(&kit_host);
}
