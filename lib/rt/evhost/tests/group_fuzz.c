#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/evhost/tests/group_fuzz.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/pair.h"
#include "lib/rt/evstep/evstep.h"

enum { ROUNDS_MOST = 4, RUNS_MOST = 3, ACTS = 3, FRAME_SLACK = 64, ASKS_TOTAL = 96 };

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct fuzz_group {
    uint64_t start;
    uint64_t bytes;
    uint32_t first;
    uint32_t end;
    uint32_t steps;
    bool excluded;
    bool opening;
} fuzz_group;

typedef struct fuzz_rule {
    uint32_t bound;
    uint32_t asked;
    uint64_t room;
} fuzz_rule;

static const uint16_t ACT_CHOICES[ACTS] = {ACT_ORDER, ACT_REPLY, ACT_QUIET};

static evhost_config config;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint64_t most_reservation(void) {
    uint64_t most = evstep_reservation(&kit_host.plan, FRONT, DESK_ASK, false);
    uint64_t order = evstep_reservation(&kit_host.plan, BACK, BACK_ORDER, true);
    uint64_t done = evstep_reservation(&kit_host.plan, FRONT, FRONT_DONE, true);
    if (order > most) most = order;
    return done > most ? done : most;
}

static bool stepped(const kit_record *record) {
    return (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) && record->cause == 0;
}

static void count_record(fuzz_group *group, const kit_record *record) {
    group->end++;
    group->bytes += record->size + FRAME_SLACK;
    if (record->type == RAWFILE_OPEN) group->opening = true;
    if (!stepped(record)) return;
    group->steps++;
    if (record->kind == EV_KIND_STARTED || record->kind == EV_KIND_STEP_REFUSED) group->excluded = true;
}

static uint32_t group_at(uint32_t first, uint32_t end, fuzz_group *group) {
    uint32_t index = first;
    *group = (fuzz_group){.start = kit_records[first].group, .first = first, .end = first};
    while (index < end && kit_records[index].group == group->start) {
        count_record(group, &kit_records[index]);
        index++;
    }
    return index;
}

static bool takes_older(const fuzz_group *next, uint64_t before) {
    for (uint32_t index = next->first; index < next->end; index++) {
        const kit_record *record = &kit_records[index];
        if (!stepped(record)) continue;
        if (record->type == RAWFILE_EVENT || record->origin.offset < before) return true;
    }
    return false;
}

static bool closed_short(const fuzz_group *group, const fuzz_group *next, const fuzz_rule *rule) {
    if (group->excluded || group->opening || next->opening || next->excluded) return false;
    if (group->steps >= rule->bound || group->bytes + rule->room > kit_host.group_limit) return false;
    return takes_older(next, group->start);
}

static void check_batch(uint32_t first, uint32_t end, const fuzz_rule *rule) {
    fuzz_group group;
    fuzz_group next;
    uint32_t index;
    if (first >= end) return;
    index = group_at(first, end, &group);
    require(group.steps <= rule->bound);
    while (index < end) {
        index = group_at(index, end, &next);
        require(next.steps <= rule->bound);
        require(!closed_short(&group, &next, rule));
        group = next;
    }
}

static void push_asks(fuzz_bytes *bytes, fuzz_rule *rule) {
    uint32_t asks = next_byte(bytes) % (DEMO_INBOX_INPUTS + 1u);
    uint8_t mix = next_byte(bytes);
    if (asks > ASKS_TOTAL - rule->asked) asks = ASKS_TOTAL - rule->asked;
    rule->asked += asks;
    for (uint32_t index = 0; index < asks; index++) {
        uint16_t act = (mix & 1u) != 0 ? ACT_ORDER : ACT_CHOICES[(mix + index) % ACTS];
        if (kit_ask(index + 1u, act) != EVHOST_OK) return;
    }
}

static void run_batch(fuzz_bytes *bytes, const fuzz_rule *rule) {
    uint32_t runs = 1u + next_byte(bytes) % RUNS_MOST;
    uint32_t first = kit_walk();
    uint32_t end;
    require(first != UINT32_MAX);
    for (uint32_t run = 0; run < runs; run++) {
        evhost_rc result = evhost_run(&kit_host, NULL);
        require(result == EVHOST_OK || result == EVHOST_IDLE);
    }
    end = kit_walk();
    require(end != UINT32_MAX && end >= first);
    check_batch(first, end, rule);
}

static void reopen(void) {
    evhost_close(&kit_host);
    require(kit_open(&config, NULL) == EVHOST_OK);
    require(kit_states_match());
}

void group_fuzz_one(uint16_t group_steps, uint32_t bound, const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    fuzz_rule rule = {.bound = bound};
    uint32_t rounds = 1u + next_byte(&bytes) % ROUNDS_MOST;
    kit_reset();
    config = kit_config(&pair_demo_application);
    config.group_steps = group_steps;
    config.check_states = false;
    require(kit_open(&config, NULL) == EVHOST_OK);
    rule.room = most_reservation();
    for (uint32_t round = 0; round < rounds; round++) {
        push_asks(&bytes, &rule);
        run_batch(&bytes, &rule);
        if ((next_byte(&bytes) & 1u) != 0) reopen();
    }
    require(kit_drain(NULL) == EVHOST_IDLE && kit_states_match());
    evhost_close(&kit_host);
}
