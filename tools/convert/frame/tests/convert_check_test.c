#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 31, NOW = 7000, TOO_MUCH = 5000 };

static convert_rc convert_on(const ev_application *application, convert_report *report) {
    convert_config config = convert_frame_kit_config();
    config.application = application;
    if (!kit_log_store()) return CONVERT_OLD_IO;
    return kit_convert_with(&config, report);
}

static void expect_range(ctest_t *test, uint16_t kind, const char *field, uint64_t value) {
    convert_report report;
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_I64(test, report.validity, EVCAT_OUT_OF_RANGE);
    CHECK_EQ_U64(test, report.kind, kind);
    CHECK_EQ_STR(test, report.field, field);
    CHECK_EQ_U64(test, report.value, value);
    CHECK(test, !report.in_tail);
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
    CHECK_EQ_I64(test, kit_host_open(kit_name(report.temporary)), EVHOST_LINKS);
}

static void t_every_record_is_value_checked(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    convert_frame_kit_log_called(PERSON_HIGH + 1, NOW);
    kit_log_note(OLD_NOTE, 1, 1, 0);
    expect_range(test, LEDGER_CALL, "person", PERSON_HIGH + 1);
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_HELD, 0, TOO_MUCH, 0);
    expect_range(test, LEDGER_NOTED, "amount", TOO_MUCH);
    CHECK(test, convert_frame_kit_reset());
    kit_map.figures = true;
    for (int index = 0; index <= FIGURE_COUNT_HIGH; index++) kit_log_note(OLD_NOTE, 0, 1, 0);
    expect_range(test, LEDGER_FIGURE, "count", FIGURE_COUNT_HIGH + 1);
    CHECK(test, convert_frame_kit_reset());
    kit_map.short_payload = true;
    kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_LAYOUT);
    CHECK_EQ_I64(test, report.validity, EVCAT_SHORT);
    CHECK_EQ_U64(test, report.kind, LEDGER_NOTED);
}

static void t_a_value_out_of_range_stops_with_kind_field_and_value(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_NOTE, 0, 1, 0);
    kit_log_note(OLD_POST, 0, TOO_MUCH, 0);
    expect_range(test, BOARD_POSTED, "amount", TOO_MUCH);
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_NOTE, 0, -TOO_MUCH, 0);
    kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_U64(test, report.system, EAST);
    CHECK_EQ_STR(test, report.field, "amount");
    CHECK_EQ_I64(test, (int32_t)(uint32_t)report.value, -TOO_MUCH);
    CHECK_EQ_U64(test, report.old_seq, 1);
    CHECK(test, convert_frame_kit_reset());
    kit_map.ignore_failures = true;
    kit_log_note(OLD_NOTE, 0, TOO_MUCH, 0);
    kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_U64(test, report.events, 0);
}

static void t_an_unmapped_kind_stops_with_its_id(ctest_t *test) {
    convert_report report;
    kit_old old = {OLD_NOTE, OLD_FIXTURE_VERSION + 1u, 0, {1, 1, 0, 0}};
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_NOTE, 0, 1, 0);
    kit_log_note(OLD_STRANGE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_STRANGE);
    CHECK_EQ_U64(test, report.old_seq, 2);
    CHECK_EQ_U64(test, report.old_offset, CONVERT_OLD_HEADER_BYTES + CONVERT_OLD_RECORD_BYTES);
    CHECK_EQ_U64(test, simfs_steps(&kit_new_fs), 0);
    CHECK(test, convert_frame_kit_reset());
    kit_log_old(&old);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_NOTE);
    CHECK_EQ_U64(test, report.old_seq, 1);
}

static void t_a_misplaced_call_record_stops(ctest_t *test) {
    convert_report report;
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    uint32_t corr;
    memset(payload, 0, sizeof payload);
    CHECK(test, convert_frame_kit_reset());
    convert_frame_kit_log_raw(payload, CONVERT_OLD_CALLED, CONVERT_OLD_CALLED_VERSION, 9);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_CALL);
    CHECK(test, convert_frame_kit_reset());
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, NOW);
    convert_frame_kit_log_raw(payload, CONVERT_OLD_CALLED, CONVERT_OLD_CALLED_VERSION, corr);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_CALL);
    CHECK_EQ_U64(test, report.old_seq, 2);
    CHECK(test, convert_frame_kit_reset());
    payload[20] = 1;
    convert_frame_kit_log_raw(payload, CONVERT_OLD_CALLED, CONVERT_OLD_CALLED_VERSION, 1);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_CALL);
    CHECK(test, convert_frame_kit_reset());
    convert_frame_kit_log_raw(payload, CONVERT_OLD_CALLED, CONVERT_OLD_CALLED_VERSION + 1u, 1);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_CALL);
}

static void t_imported_call_entries_are_checked(ctest_t *test) {
    convert_report report;
    uint32_t corr;
    CHECK(test, convert_frame_kit_reset());
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, NOW);
    kit_log_note(OLD_NOTE, corr, 1, 0);
    kit_log_note(OLD_POST, corr, 2, 0);
    CHECK_EQ_I64(test, convert_on(&fixture_app_uncalled, &report), CONVERT_NO_CALL_KIND);
    CHECK_EQ_U64(test, report.system, WEST);
    CHECK_EQ_U64(test, report.events, 2);
    CHECK(test, convert_frame_kit_reset());
    kit_log_note(OLD_POST, 0, 2, 0);
    CHECK_EQ_I64(test, convert_on(&fixture_app_uncalled, &report), CONVERT_OK);
    CHECK(test, convert_frame_kit_reset());
    CHECK_EQ_I64(test, convert_on(&fixture_app_miscalled, &report), CONVERT_CALL_ENTRY);
    CHECK_EQ_U64(test, report.system, WEST);
}

static void t_a_kind_outside_the_system_scopes_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_frame_kit_reset());
    kit_map.emit_outside_scope = true;
    kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_KIND);
    CHECK_EQ_U64(test, report.kind, EV_KIND_STARTED);
}

static void t_two_claims_of_one_kind_are_refused(ctest_t *test) {
    static convert_report report;
    static convert_config config;
    convert_mapping both[2];
    CHECK(test, convert_frame_kit_reset());
    convert_frame_kit_log_called(PERSON, NOW);
    kit_log_note(OLD_POST, 1, 1, 0);
    CHECK(test, kit_log_store());
    config = convert_frame_kit_config();
    both[0] = fixture_mapping(&kit_map);
    both[1] = fixture_rival_mapping();
    config.mappings = both;
    config.mapping_count = 2;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_CLAIMS);
    CHECK_EQ_U64(test, report.old_type, OLD_POST);
    both[1] = fixture_greedy_mapping();
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_CLAIMS);
    CHECK_EQ_U64(test, report.old_type, CONVERT_OLD_CALLED);
    CHECK_EQ_U64(test, simfs_steps(&kit_new_fs), 0);
}

static void t_bad_arguments_are_refused_before_any_io(ctest_t *test) {
    static convert_report report;
    static convert_config config;
    CHECK(test, convert_frame_kit_reset());
    CHECK(test, kit_log_store());
    config = convert_frame_kit_config();
    CHECK_EQ_I64(test, convert_run(NULL, &config, &report), CONVERT_ARG);
    CHECK_EQ_I64(test, kit_convert_with(NULL, &report), CONVERT_ARG);
    config.name = kit_name("a_name_that_is_far_too_long_for_a_temporary_file_name");
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config = convert_frame_kit_config();
    config.memory_bytes = convert_memory_bytes(&config) - 1u;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config = convert_frame_kit_config();
    config.memory = config.memory + 1;
    config.memory_bytes -= 1u;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config = convert_frame_kit_config();
    config.mover.move = NULL;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config = convert_frame_kit_config();
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES - 8u;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    CHECK_EQ_U64(test, simfs_steps(&kit_new_fs), 0);
}

static void t_an_existing_output_is_never_replaced(ctest_t *test) {
    convert_report report;
    ports_kfs_t files = simfs_port(&kit_new_fs);
    unsigned char held[4] = {1, 2, 3, 4};
    CHECK(test, convert_frame_kit_reset());
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, kit_out_name(), held, sizeof held, 0600), PORTS_KFS_OK);
    kit_log_note(OLD_NOTE, 0, 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_EXISTS);
    CHECK(test, !kit_exists(&kit_new_fs, kit_name("events.part1")));
}

CTEST_SUITE("convert_check", {"every_record_is_value_checked", t_every_record_is_value_checked},
            {"a_value_out_of_range_stops_with_kind_field_and_value",
             t_a_value_out_of_range_stops_with_kind_field_and_value},
            {"an_unmapped_kind_stops_with_its_id", t_an_unmapped_kind_stops_with_its_id},
            {"a_misplaced_call_record_stops", t_a_misplaced_call_record_stops},
            {"imported_call_entries_are_checked", t_imported_call_entries_are_checked},
            {"a_kind_outside_the_system_scopes_stops", t_a_kind_outside_the_system_scopes_stops},
            {"two_claims_of_one_kind_are_refused", t_two_claims_of_one_kind_are_refused},
            {"bad_arguments_are_refused_before_any_io", t_bad_arguments_are_refused_before_any_io},
            {"an_existing_output_is_never_replaced", t_an_existing_output_is_never_replaced})
