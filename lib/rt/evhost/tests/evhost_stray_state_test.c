#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { GROUP_ASKS = 3, FILE_ROOM = 65536, CLERK_INSTANCE = 0 };

typedef struct group_seen {
    uint32_t asks;
    uint64_t ask_seqs[GROUP_ASKS];
    uint64_t ask_groups[GROUP_ASKS];
    uint64_t refusal_group;
    bool read;
    uint32_t refusals;
    uint32_t replies;
    ev_step_refused refusal;
} group_seen;

static _Alignas(8) unsigned char file_bytes[FILE_ROOM];

static void open_checked(ctest_t *test) {
    evhost_config config;
    kit_reset();
    memset(&pair_knob, 0, sizeof pair_knob);
    config = kit_config(&pair_application);
    config.check_states = true;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static void note_ask(group_seen *seen, const kit_record *record) {
    if (seen->asks < GROUP_ASKS) seen->ask_seqs[seen->asks] = record->seq;
    if (seen->asks < GROUP_ASKS) seen->ask_groups[seen->asks] = record->group;
    seen->asks++;
}

static void note_refusal(group_seen *seen, const kit_record *record) {
    uint64_t payload_at = record->offset + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES;
    seen->refusal_group = record->group;
    if (payload_at + sizeof seen->refusal <= FILE_ROOM) memcpy(&seen->refusal, file_bytes + payload_at, sizeof seen->refusal);
    seen->refusals++;
}

static group_seen walk_group(void) {
    group_seen seen;
    uint64_t size = 0;
    uint32_t count = kit_walk();
    memset(&seen, 0, sizeof seen);
    seen.read = kit_read_file(file_bytes, sizeof file_bytes, &size);
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->system != FRONT) continue;
        if (record->kind == DESK_ASK) note_ask(&seen, record);
        if (record->kind == EV_KIND_STEP_REFUSED) note_refusal(&seen, record);
        if (record->kind == DESK_REPLY) seen.replies++;
    }
    return seen;
}

static void run_group(ctest_t *test, uint32_t stray_at) {
    unsigned char *target = (unsigned char *)pair_back_state() + offsetof(work_sum, job_sum);
    evhost_ran ran;
    open_checked(test);
    pair_knob.stray_cheat = CHEAT_STATE;
    pair_knob.state_target = target;
    for (uint32_t index = 0; index < GROUP_ASKS; index++) {
        CHECK_EQ_I64(test, kit_ask(41u + index, index == stray_at ? ACT_STRAY : ACT_REPLY), EVHOST_OK);
    }
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.refused, 1);
    CHECK_EQ_U64(test, ran.steps, stray_at + 1u);
    CHECK_EQ_U64(test, *target, STATE_FLIP);
    *target ^= STATE_FLIP;
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK(test, kit_states_match());
}

static void check_refused(ctest_t *test, uint32_t stray_at) {
    group_seen seen;
    run_group(test, stray_at);
    seen = walk_group();
    CHECK(test, seen.read);
    CHECK_EQ_U64(test, seen.asks, GROUP_ASKS);
    CHECK_EQ_U64(test, seen.refusals, 1);
    CHECK_EQ_U64(test, seen.replies, GROUP_ASKS - 1u);
    CHECK_EQ_U64(test, seen.refusal_group, seen.ask_groups[0]);
    CHECK_EQ_U64(test, seen.refusal_group, seen.ask_groups[stray_at]);
    CHECK(test, stray_at + 1u == GROUP_ASKS || seen.ask_groups[stray_at + 1u] != seen.refusal_group);
    CHECK_EQ_U64(test, seen.refusal.reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_U64(test, seen.refusal.module, CLERK_INSTANCE);
    CHECK_EQ_U64(test, seen.refusal.kind, DESK_ASK);
    CHECK_EQ_U64(test, seen.refusal.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, seen.refusal.at_seq, seen.ask_seqs[stray_at]);
}

static void t_a_stray_write_in_the_first_step_of_a_group_is_refused(ctest_t *test) {
    check_refused(test, 0);
}

static void t_a_stray_write_in_the_last_step_of_a_group_is_refused(ctest_t *test) {
    check_refused(test, GROUP_ASKS - 1u);
}

CTEST_SUITE("evhost_stray_state",
            {"a_stray_write_in_the_first_step_of_a_group_is_refused",
             t_a_stray_write_in_the_first_step_of_a_group_is_refused},
            {"a_stray_write_in_the_last_step_of_a_group_is_refused",
             t_a_stray_write_in_the_last_step_of_a_group_is_refused})
