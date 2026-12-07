#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 7, CALL_NOW = 1000, STAMP = 2000, SECOND_NOW = 3000, MICROS = 1000000, BIG_RUN = 900 };

static int scenario(ctest_t *test) {
    convert_report report;
    uint32_t corr;
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_NOTE, 0, 1, 0);
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, CALL_NOW);
    kit_log_note(OLD_NOTE, corr, 2, 0);
    kit_log_note(OLD_POST, corr, 3, 0);
    kit_log_note(OLD_STAMPED, corr, 4, STAMP);
    kit_log_note(OLD_POST, 0, 5, 0);
    corr = (uint32_t)convert_frame_kit_log_called(PERSON + 1, SECOND_NOW);
    kit_log_note(OLD_POST, corr, 6, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.events, 9);
    CHECK_EQ_U64(test, report.deliveries, 3);
    return convert_frame_kit_read(kit_out_name());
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
        const kit_record *record = &convert_frame_kit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        CHECK_EQ_U64(test, record->head.seq, next[record->system - 1u]);
        next[record->system - 1u]++;
    }
    CHECK_EQ_U64(test, next[EAST], 5);
    CHECK_EQ_U64(test, next[WEST], 9);
    CHECK_EQ_U64(test, ended_last(&convert_frame_kit_records[count - 1], EAST), 4);
    CHECK_EQ_U64(test, ended_last(&convert_frame_kit_records[count - 1], WEST), 8);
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
    if (record->group == convert_frame_kit_records[calls[0]].group) return convert_frame_kit_records[calls[record->system - 1u]].head.seq;
    if (record->group == convert_frame_kit_records[calls[2]].group) return convert_frame_kit_records[calls[2]].head.seq;
    return 0;
}

static void check_causes(ctest_t *test, int count, const int *calls) {
    for (int index = 0; index < count; index++) {
        const kit_record *record = &convert_frame_kit_records[index];
        if (record->type != RAWFILE_EVENT || record->head.kind == LEDGER_CALL) continue;
        CHECK_EQ_U64(test, record->head.cause, expected_cause(record, calls));
    }
}

static void t_called_becomes_imported_call_per_system(ctest_t *test) {
    int count = scenario(test);
    int calls[3] = {convert_frame_kit_find(RAWFILE_EVENT, EAST, LEDGER_CALL, 0), convert_frame_kit_find(RAWFILE_EVENT, WEST, BOARD_CALL, 0), -1};
    bool found;
    calls[2] = convert_frame_kit_find(RAWFILE_EVENT, WEST, BOARD_CALL, calls[1] + 1);
    found = calls[0] > 0 && calls[1] > 0 && calls[2] > calls[1];
    CHECK(test, found);
    if (!found) return;
    CHECK_EQ_I64(test, convert_frame_kit_find(RAWFILE_EVENT, EAST, LEDGER_CALL, calls[0] + 1), -1);
    check_call(test, &convert_frame_kit_records[calls[0]], PERSON);
    check_call(test, &convert_frame_kit_records[calls[1]], PERSON);
    check_call(test, &convert_frame_kit_records[calls[2]], PERSON + 1);
    CHECK_EQ_U64(test, convert_frame_kit_records[calls[0]].group, convert_frame_kit_records[calls[1]].group);
    check_causes(test, count, calls);
}

static int origin_of(int count, const kit_record *received) {
    for (int index = 0; index < count; index++) {
        if (convert_frame_kit_records[index].type == RAWFILE_EVENT && convert_frame_kit_records[index].offset == received->origin.offset) return index;
    }
    return -1;
}

static void t_deliveries_are_in_a_later_group(ctest_t *test) {
    int count = scenario(test);
    int delivered = 0;
    for (int index = 0; index < count; index++) {
        const kit_record *record = &convert_frame_kit_records[index];
        int origin;
        if (record->type != RAWFILE_RECEIVED) continue;
        origin = origin_of(count, record);
        CHECK(test, origin >= 0);
        if (origin < 0) continue;
        delivered++;
        CHECK(test, record->group > convert_frame_kit_records[origin].group);
        CHECK_EQ_U64(test, record->origin.system, convert_frame_kit_records[origin].system);
        CHECK_EQ_U64(test, record->origin.seq, convert_frame_kit_records[origin].head.seq);
        CHECK_EQ_I64(test, record->head.time_us, convert_frame_kit_records[origin].head.time_us);
        CHECK_EQ_I64(test, record->head.kind, WEST_NOTED);
        CHECK_EQ_MEM(test, record->copy, record->bytes, convert_frame_kit_records[origin].copy, convert_frame_kit_records[origin].bytes);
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
        const kit_record *record = &convert_frame_kit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        if (record->system == EAST + 1u) CHECK_EQ_I64(test, record->head.time_us, east[record->head.seq - 1u]);
        if (record->system == WEST + 1u) CHECK_EQ_I64(test, record->head.time_us, west[record->head.seq - 1u]);
    }
}

static void t_a_stamp_past_the_time_range_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_STAMPED, 0, 1, INT64_MAX / MICROS + 1);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_TIME);
    CHECK_EQ_U64(test, report.value, (uint64_t)(INT64_MAX / MICROS + 1));
    CHECK_EQ_U64(test, report.old_seq, 1);
    CHECK(test, convert_frame_kit_reset());
    convert_frame_kit_log_called(PERSON, INT64_MIN / MICROS - 1);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_TIME);
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
}

static void t_a_plain_run_too_large_for_a_group_is_split(ctest_t *test) {
    static convert_report report;
    static evreplay_report replayed;
    CHECK(test, convert_frame_kit_reset());
    for (int index = 0; index < BIG_RUN; index++) kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.events, BIG_RUN);
    CHECK_EQ_U64(test, report.deliveries, BIG_RUN);
    CHECK_EQ_U64(test, report.groups, 6);
    CHECK_EQ_I64(test, kit_replay(kit_out_name(), false, &replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.imported, 2u * BIG_RUN);
    CHECK_EQ_U64(test, fixture_wall_state()->noted, BIG_RUN);
}

static void t_a_call_group_too_large_for_a_group_stops(ctest_t *test) {
    static convert_report report;
    uint32_t corr;
    CHECK(test, convert_frame_kit_reset());
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, CALL_NOW);
    for (int index = 0; index < BIG_RUN; index++) kit_log_note(OLD_NOTE, corr, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_FULL);
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
    CHECK(test, report.events > 0 && report.events < BIG_RUN);
}

CTEST_SUITE("convert_groups", {"seq_starts_at_one_per_system", t_seq_starts_at_one_per_system},
            {"called_becomes_imported_call_per_system", t_called_becomes_imported_call_per_system},
            {"deliveries_are_in_a_later_group", t_deliveries_are_in_a_later_group},
            {"head_time_is_the_old_stamp", t_head_time_is_the_old_stamp},
            {"a_stamp_past_the_time_range_stops", t_a_stamp_past_the_time_range_stops},
            {"a_plain_run_too_large_for_a_group_is_split", t_a_plain_run_too_large_for_a_group_is_split},
            {"a_call_group_too_large_for_a_group_stops", t_a_call_group_too_large_for_a_group_stops})
