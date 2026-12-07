#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

static kit_walk walk;
static _Alignas(8) unsigned char first_area[KIT_AREA_BYTES];

static void put_le(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static uint64_t time_bits(int64_t time_us) {
    uint64_t bits;
    memcpy(&bits, &time_us, sizeof bits);
    return bits;
}

static void t_input_record_bytes_are_pinned(ctest_t *test) {
    static const unsigned char script[3] = {'a', 'b', 'c'};
    unsigned char expected[64];
    probe_go order = {.act = GO_QUIET, .arg = 0x1234, .script_bytes = 3, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    memset(expected, 0, sizeof expected);
    put_le(expected + 4, 64, 4);
    put_le(expected + 8, 1, 2);
    expected[10] = 1;
    put_le(expected + 16, 11, 4);
    put_le(expected + 20, PROBE_GO, 2);
    put_le(expected + 24, KIT_SEQ, 8);
    put_le(expected + 40, time_bits(kit_time), 8);
    put_le(expected + 50, 0x1234, 2);
    put_le(expected + 52, 3, 2);
    memcpy(expected + 56, script, sizeof script);
    put_le(expected, rawfile_crc32c(expected + 4, 60), 4);
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_MEM(test, kit->area.bytes, sizeof expected, expected, sizeof expected);
    CHECK_EQ_U64(test, kit->area.used, 64);
    CHECK(test, kit_zero_from(kit, 64) && kit_guards_hold(kit));
}

static void t_routed_input_record_bytes_are_pinned(ctest_t *test) {
    unsigned char expected[72];
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    memset(expected, 0, sizeof expected);
    put_le(expected + 4, 72, 4);
    put_le(expected + 8, 1, 2);
    expected[10] = 2;
    put_le(expected + 12, 2, 4);
    put_le(expected + 16, 9, 8);
    put_le(expected + 24, 4096, 8);
    put_le(expected + 32, 8, 4);
    put_le(expected + 36, LAB_NOTE, 2);
    put_le(expected + 40, KIT_SEQ, 8);
    put_le(expected + 56, time_bits(kit_time), 8);
    put_le(expected + 64, 77, 8);
    put_le(expected, rawfile_crc32c(expected + 4, 68), 4);
    kit_routed(kit, 77, 9);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_MEM(test, kit->area.bytes, sizeof expected, expected, sizeof expected);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 2);
    CHECK_EQ_U64(test, walk.records[1].type, RAWFILE_EVENT);
    CHECK_EQ_U64(test, walk.records[1].head.kind, PROBE_SECOND);
    CHECK_EQ_U64(test, walk.records[1].head.cause, KIT_SEQ);
    CHECK_EQ_I64(test, walk.records[1].head.time_us, kit_time);
}

typedef struct expected_record {
    uint16_t kind;
    uint64_t cause;
    uint32_t index;
    uint32_t seen;
} expected_record;

static const expected_record fan[] = {
    {PROBE_GO, 0, 0, 0},       {PROBE_FIRST, 41, 0, 0},   {PROBE_FIRST, 41, 1, 0},   {PROBE_FIRST, 41, 2, 0},
    {PROBE_SECOND, 42, 0, 1},  {PROBE_SECOND, 42, 1, 1},  {PROBE_SECOND, 42, 0, 1},  {PROBE_SECOND, 43, 10, 2},
    {PROBE_SECOND, 43, 11, 2}, {PROBE_SECOND, 43, 1, 2},  {PROBE_SECOND, 44, 20, 3}, {PROBE_SECOND, 44, 21, 3},
    {PROBE_SECOND, 44, 2, 3},
};

enum { FAN_RECORDS = sizeof fan / sizeof fan[0] };

static uint32_t index_of(const rawfile_record *record) {
    uint32_t index;
    memcpy(&index, record->payload, sizeof index);
    return record->head.kind == PROBE_GO ? 0 : index;
}

static uint32_t seen_of(const rawfile_record *record) {
    probe_first first;
    probe_second second;
    if (record->head.kind == PROBE_FIRST) {
        memcpy(&first, record->payload, sizeof first);
        return first.seen;
    }
    if (record->head.kind != PROBE_SECOND) return 0;
    memcpy(&second, record->payload, sizeof second);
    return second.seen;
}

static lab_kit *run_fan(void) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_act(kit, GO_FAN, 3);
    return kit;
}

static void t_fan_out_cascade_runs_breadth_first(ctest_t *test) {
    lab_kit *kit = run_fan();
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_NONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, FAN_RECORDS);
    for (uint32_t index = 0; index < walk.count && index < FAN_RECORDS; index++) {
        CHECK_EQ_U64(test, walk.records[index].head.kind, fan[index].kind);
        CHECK_EQ_U64(test, walk.records[index].head.seq, KIT_SEQ + index);
        CHECK_EQ_U64(test, index_of(&walk.records[index]), fan[index].index);
    }
}

static void t_cause_names_the_handled_record(ctest_t *test) {
    lab_kit *kit = run_fan();
    CHECK(test, kit_walk_area(kit, &walk));
    for (uint32_t index = 0; index < walk.count && index < FAN_RECORDS; index++) {
        CHECK_EQ_U64(test, walk.records[index].head.cause, fan[index].cause);
    }
}

static void t_handler_sees_state_before_its_event(ctest_t *test) {
    lab_kit *kit = run_fan();
    CHECK(test, kit_walk_area(kit, &walk));
    for (uint32_t index = 1; index < walk.count && index < FAN_RECORDS; index++) {
        CHECK_EQ_U64(test, seen_of(&walk.records[index]), fan[index].cause - KIT_SEQ);
        CHECK_EQ_U64(test, seen_of(&walk.records[index]), fan[index].seen);
    }
}

static void t_two_handlers_of_one_event_see_the_same_state(ctest_t *test) {
    lab_kit *kit = run_fan();
    probe_second from_act;
    probe_second from_watch;
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK(test, kit_second_at(&walk, 4, &from_act) && kit_second_at(&walk, 6, &from_watch));
    CHECK_EQ_U64(test, from_act.seen, 1);
    CHECK_EQ_U64(test, from_watch.seen, from_act.seen);
}

static void t_folds_run_after_handlers_in_seq_order(ctest_t *test) {
    lab_kit *kit = run_fan();
    const probe_seen *seen = lab_seen_state();
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, seen->count, FAN_RECORDS);
    for (uint32_t index = 0; index < FAN_RECORDS; index++) CHECK_EQ_U64(test, seen->seqs[index], KIT_SEQ + index);
}

static void t_seq_is_given_at_return_in_commit_order(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_second first;
    probe_second second;
    CHECK_EQ_I64(test, kit_act(kit, GO_TWO_RESERVATIONS, 0), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK(test, kit_second_at(&walk, 1, &first) && kit_second_at(&walk, 2, &second));
    CHECK_EQ_U64(test, walk.records[1].head.seq, KIT_SEQ + 1u);
    CHECK_EQ_U64(test, first.index, 1);
    CHECK_EQ_U64(test, walk.records[2].head.seq, KIT_SEQ + 2u);
    CHECK_EQ_U64(test, second.index, 2);
    CHECK_EQ_U64(test, kit->result.next_seq, KIT_SEQ + 3u);
}

static void check_times(ctest_t *test, const lab_kit *kit, int64_t time_us) {
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK(test, walk.count > 1);
    for (uint32_t index = 0; index < walk.count; index++) CHECK_EQ_I64(test, walk.records[index].head.time_us, time_us);
}

static void t_every_record_carries_the_input_time(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    probe_go order = {.act = GO_FAN, .arg = 2, .script_bytes = 0, .reserved = 0};
    kit_go(kit, &order, NULL);
    kit->input.head.time_us = INT64_MIN;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    check_times(test, kit, INT64_MIN);
    kit_go(kit, &order, NULL);
    kit->input.head.seq = kit->result.next_seq;
    kit->input.head.time_us = kit_time - 86400000000;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.start, walk.records[walk.count - 1u].offset + walk.records[walk.count - 1u].size);
    check_times(test, kit, kit_time - 86400000000);
    kit_routed(kit, 5, 3);
    kit->input.head.seq = kit->result.next_seq;
    kit->input.head.time_us = -5;
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    check_times(test, kit, -5);
}

static void t_slots_are_relocated_at_reserve_per_instance(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    echo_ping probe;
    echo_ping mirror;
    kit_started(kit, 3);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK(test, kit_walk_area(kit, &walk));
    CHECK_EQ_U64(test, walk.count, 3);
    CHECK_EQ_U64(test, walk.records[1].head.kind, PROBE_PING);
    CHECK_EQ_U64(test, walk.records[2].head.kind, MIRROR_PING);
    memcpy(&probe, walk.records[1].payload, sizeof probe);
    memcpy(&mirror, walk.records[2].payload, sizeof mirror);
    CHECK_EQ_U64(test, probe.kind, PROBE_PING);
    CHECK_EQ_U64(test, probe.base, LAB_PROBE_BASE);
    CHECK_EQ_U64(test, mirror.kind, MIRROR_PING);
    CHECK_EQ_U64(test, mirror.base, LAB_MIRROR_BASE);
    CHECK_EQ_U64(test, mirror.system, 1);
    CHECK_EQ_U64(test, mirror.starts, 3);
    CHECK_EQ_U64(test, walk.records[2].head.cause, KIT_SEQ);
}

static void t_same_input_against_same_states_gives_same_bytes(ctest_t *test) {
    static const unsigned char script[] = {0, 0, 7, 2, 3, 1, 9, 9, 3, 12};
    probe_go order = {.act = GO_SCRIPT, .arg = 0, .script_bytes = sizeof script, .reserved = 0};
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    evstep_result first_result;
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK(test, kit->area.used > 64);
    memcpy(first_area, kit->area.bytes, KIT_AREA_BYTES);
    first_result = kit->result;
    kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit_go(kit, &order, script);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    CHECK_EQ_MEM(test, kit->area.bytes, KIT_AREA_BYTES, first_area, KIT_AREA_BYTES);
    CHECK_EQ_MEM(test, &kit->result, sizeof kit->result, &first_result, sizeof first_result);
}

static void t_result_names_the_step(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&lab_application, EVWIRE_STRICT);
    kit->area.used = 64;
    CHECK_EQ_I64(test, kit_act(kit, GO_FAN, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, kit->result.start, 64);
    CHECK_EQ_U64(test, kit->result.records, 5);
    CHECK_EQ_U64(test, kit->result.bytes, kit->area.used - 64u);
    CHECK_EQ_U64(test, kit->result.next_seq, KIT_SEQ + 5u);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, kit->result.instance, EV_NO_INSTANCE);
    CHECK_EQ_U64(test, kit->result.kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kit->result.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kit->result.at_seq, 0);
    CHECK(test, kit_zero_from(kit, kit->area.used));
}

CTEST_SUITE("evstep_order", {"input_record_bytes_are_pinned", t_input_record_bytes_are_pinned},
            {"routed_input_record_bytes_are_pinned", t_routed_input_record_bytes_are_pinned},
            {"fan_out_cascade_runs_breadth_first", t_fan_out_cascade_runs_breadth_first},
            {"cause_names_the_handled_record", t_cause_names_the_handled_record},
            {"handler_sees_state_before_its_event", t_handler_sees_state_before_its_event},
            {"two_handlers_of_one_event_see_the_same_state", t_two_handlers_of_one_event_see_the_same_state},
            {"folds_run_after_handlers_in_seq_order", t_folds_run_after_handlers_in_seq_order},
            {"seq_is_given_at_return_in_commit_order", t_seq_is_given_at_return_in_commit_order},
            {"every_record_carries_the_input_time", t_every_record_carries_the_input_time},
            {"slots_are_relocated_at_reserve_per_instance", t_slots_are_relocated_at_reserve_per_instance},
            {"same_input_against_same_states_gives_same_bytes", t_same_input_against_same_states_gives_same_bytes},
            {"result_names_the_step", t_result_names_the_step})
