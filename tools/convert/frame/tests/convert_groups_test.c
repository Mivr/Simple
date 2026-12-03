#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 7, CALL_NOW = 1000, STAMP = 2000, SECOND_NOW = 3000, MICROS = 1000000 };

static int scenario(ctest_t *test) {
    convert_report report;
    uint32_t corr;
    CHECK(test, kit_reset());
    kit_log_note(OLD_NOTE, 0, 1, 0);
    corr = (uint32_t)kit_log_called(PERSON, CALL_NOW);
    kit_log_note(OLD_NOTE, corr, 2, 0);
    kit_log_note(OLD_POST, corr, 3, 0);
    kit_log_note(OLD_STAMPED, corr, 4, STAMP);
    kit_log_note(OLD_POST, 0, 5, 0);
    corr = (uint32_t)kit_log_called(PERSON + 1, SECOND_NOW);
    kit_log_note(OLD_POST, corr, 6, 0);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.events, 9);
    CHECK_EQ_U64(test, report.deliveries, 3);
    return kit_read(kit_out_name());
}

static uint64_t ended_last(const kit_record *mark, uint16_t system) {
    uint64_t value = 0;
    for (uint32_t byte = 0; byte < 8u; byte++) value |= (uint64_t)mark->copy[8u + 8u * system + byte] << (8u * byte);
    return value;
}

static void t_seq_starts_at_one_per_system(ctest_t *test) {
    uint64_t next[FIXTURE_SYSTEMS] = {1, 1};
    int count = scenario(test);
    CHECK(test, count > 2);
    for (int index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        CHECK_EQ_U64(test, record->head.seq, next[record->system - 1u]);
        next[record->system - 1u]++;
    }
    CHECK_EQ_U64(test, next[EAST], 5);
    CHECK_EQ_U64(test, next[WEST], 9);
    CHECK_EQ_U64(test, ended_last(&kit_records[count - 1], EAST), 4);
    CHECK_EQ_U64(test, ended_last(&kit_records[count - 1], WEST), 8);
}

static void check_call(ctest_t *test, const kit_record *record, uint32_t person) {
    fixture_call call;
    memcpy(&call, record->copy, sizeof call);
    CHECK_EQ_U64(test, record->bytes, sizeof call);
    CHECK_EQ_U64(test, call.person, person);
    CHECK_EQ_U64(test, call.toolset, 3);
    CHECK_EQ_U64(test, call.tool, 9);
    CHECK_EQ_U64(test, record->head.cause, 0);
}

static uint64_t expected_cause(const kit_record *record, const int *calls) {
    if (record->group == kit_records[calls[0]].group) return kit_records[calls[record->system - 1u]].head.seq;
    if (record->group == kit_records[calls[2]].group) return kit_records[calls[2]].head.seq;
    return 0;
}

static void t_called_becomes_imported_call_per_system(ctest_t *test) {
    int count = scenario(test);
    int east_call = kit_find(RAWFILE_EVENT, EAST, LEDGER_CALL, 0);
    int west_call = kit_find(RAWFILE_EVENT, WEST, BOARD_CALL, 0);
    int second_call = kit_find(RAWFILE_EVENT, WEST, BOARD_CALL, west_call + 1);
    CHECK(test, count > 0 && east_call > 0 && west_call > 0 && second_call > west_call);
    if (east_call < 0 || west_call < 0 || second_call < 0) return;
    CHECK_EQ_I64(test, kit_find(RAWFILE_EVENT, EAST, LEDGER_CALL, east_call + 1), -1);
    check_call(test, &kit_records[east_call], PERSON);
    check_call(test, &kit_records[west_call], PERSON);
    check_call(test, &kit_records[second_call], PERSON + 1);
    CHECK_EQ_U64(test, kit_records[east_call].group, kit_records[west_call].group);
    for (int index = 0; index < count; index++) {
        const int calls[] = {east_call, west_call, second_call};
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT || record->head.kind == LEDGER_CALL) continue;
        CHECK_EQ_U64(test, record->head.cause, expected_cause(record, calls));
    }
}

static int origin_of(int count, const kit_record *received) {
    for (int index = 0; index < count; index++) {
        if (kit_records[index].type == RAWFILE_EVENT && kit_records[index].offset == received->origin.offset) return index;
    }
    return -1;
}

static void t_deliveries_are_in_a_later_group(ctest_t *test) {
    int count = scenario(test);
    int delivered = 0;
    for (int index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        int origin;
        if (record->type != RAWFILE_RECEIVED) continue;
        origin = origin_of(count, record);
        CHECK(test, origin >= 0);
        if (origin < 0) continue;
        delivered++;
        CHECK(test, record->group > kit_records[origin].group);
        CHECK_EQ_U64(test, record->origin.system, kit_records[origin].system);
        CHECK_EQ_U64(test, record->origin.seq, kit_records[origin].head.seq);
        CHECK_EQ_I64(test, record->head.time_us, kit_records[origin].head.time_us);
        CHECK_EQ_I64(test, record->head.kind, WEST_NOTED);
        CHECK_EQ_MEM(test, record->copy, record->bytes, kit_records[origin].copy, kit_records[origin].bytes);
    }
    CHECK_EQ_I64(test, delivered, 3);
}

static void t_head_time_is_the_old_stamp(ctest_t *test) {
    int count = scenario(test);
    int64_t east[] = {INT64_MIN, CALL_NOW * (int64_t)MICROS, CALL_NOW * (int64_t)MICROS, STAMP * (int64_t)MICROS};
    int64_t west[] = {INT64_MIN, CALL_NOW * (int64_t)MICROS, CALL_NOW * (int64_t)MICROS, CALL_NOW * (int64_t)MICROS,
                      STAMP * (int64_t)MICROS, STAMP * (int64_t)MICROS, SECOND_NOW * (int64_t)MICROS,
                      SECOND_NOW * (int64_t)MICROS};
    for (int index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        if (record->system == EAST + 1u) CHECK_EQ_I64(test, record->head.time_us, east[record->head.seq - 1u]);
        if (record->system == WEST + 1u) CHECK_EQ_I64(test, record->head.time_us, west[record->head.seq - 1u]);
    }
}

static void t_a_stamp_past_the_time_range_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, kit_reset());
    kit_log_note(OLD_STAMPED, 0, 1, INT64_MAX / MICROS + 1);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_TIME);
    CHECK_EQ_U64(test, report.value, (uint64_t)(INT64_MAX / MICROS + 1));
    CHECK_EQ_U64(test, report.old_seq, 1);
    CHECK(test, kit_reset());
    kit_log_called(PERSON, INT64_MIN / MICROS - 1);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_TIME);
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
}

CTEST_SUITE("convert_groups", {"seq_starts_at_one_per_system", t_seq_starts_at_one_per_system},
            {"called_becomes_imported_call_per_system", t_called_becomes_imported_call_per_system},
            {"deliveries_are_in_a_later_group", t_deliveries_are_in_a_later_group},
            {"head_time_is_the_old_stamp", t_head_time_is_the_old_stamp},
            {"a_stamp_past_the_time_range_stops", t_a_stamp_past_the_time_range_stops})
