#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 41, NOW = 9000, LATE = 9500, MICROS = 1000000 };

static void notes_and_a_call(void) {
    uint32_t corr;
    kit_log_note(OLD_NOTE, 0, 1, 0);
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, NOW);
    kit_log_note(OLD_NOTE, corr, 2, 0);
    kit_log_note(OLD_POST, corr, 4, 0);
    kit_log_note(OLD_STAMPED, 0, 3, LATE);
    kit_log_note(OLD_POST, 0, 5, 0);
}

static int last_of(int count, rawfile_type type, uint16_t system, uint16_t kind) {
    int found = -1;
    for (int index = 0; index < count; index++) {
        const kit_record *record = &convert_frame_kit_records[index];
        if (record->type == type && record->system == system + 1u && record->head.kind == kind) found = index;
    }
    return found;
}

static void check_figure(ctest_t *test, int count, int figure, int delivered) {
    fixture_figure value;
    CHECK(test, figure > 0 && delivered > figure);
    if (figure <= 0 || delivered <= figure) return;
    memcpy(&value, convert_frame_kit_records[figure].copy, sizeof value);
    CHECK_EQ_U64(test, value.count, 3);
    CHECK_EQ_I64(test, value.total, 6);
    CHECK_EQ_I64(test, convert_frame_kit_records[figure].head.time_us, (int64_t)LATE * MICROS);
    CHECK_EQ_U64(test, convert_frame_kit_records[figure].head.cause, 0);
    CHECK(test, convert_frame_kit_records[figure].group > convert_frame_kit_records[figure - 1].group);
    CHECK(test, convert_frame_kit_records[delivered].group > convert_frame_kit_records[figure].group);
    CHECK(test, convert_frame_kit_records[count - 1].group > convert_frame_kit_records[delivered].group);
    CHECK(test, last_of(count, RAWFILE_EVENT, EAST, LEDGER_NOTED) < figure);
    CHECK(test, last_of(count, RAWFILE_RECEIVED, WEST, WEST_NOTED) < figure);
}

static void t_a_fold_only_pass_reads_the_file_being_written(ctest_t *test) {
    convert_report report;
    int count;
    CHECK(test, convert_frame_kit_reset());
    kit_map.figures = true;
    notes_and_a_call();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, kit_map.afters, 1);
    CHECK_EQ_U64(test, kit_map.seen_noted, 3);
    CHECK_EQ_I64(test, kit_map.seen_total, 6);
    count = convert_frame_kit_read(kit_out_name());
    CHECK(test, count > 2);
    check_figure(test, count, last_of(count, RAWFILE_EVENT, EAST, LEDGER_FIGURE),
                 last_of(count, RAWFILE_RECEIVED, WEST, WEST_FIGURE));
    CHECK_EQ_U64(test, fixture_book_state()->figures, 1);
    CHECK_EQ_U64(test, fixture_wall_state()->figures, 1);
}

static void t_a_pass_that_emits_nothing_adds_no_group(ctest_t *test) {
    convert_report with;
    convert_report without;
    CHECK(test, convert_frame_kit_reset());
    notes_and_a_call();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&without), CONVERT_OK);
    CHECK_EQ_U64(test, kit_map.afters, 1);
    CHECK(test, convert_frame_kit_reset());
    kit_map.figures = true;
    notes_and_a_call();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&with), CONVERT_OK);
    CHECK_EQ_U64(test, with.groups, without.groups + 2u);
    CHECK_EQ_U64(test, with.events, without.events + 1u);
    CHECK_EQ_U64(test, with.deliveries, without.deliveries + 1u);
}

static void t_the_pass_memory_is_part_of_the_frame_memory(ctest_t *test) {
    convert_report report;
    convert_config config;
    CHECK(test, convert_frame_kit_reset());
    kit_map.figures = true;
    notes_and_a_call();
    CHECK(test, kit_log_store());
    config = convert_frame_kit_config();
    config.window_bytes = KIT_WINDOW_BYTES + 8u;
    config.memory_bytes = convert_memory_bytes(&config) - 8u;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_ARG);
    config.memory_bytes += 8u;
    CHECK_EQ_I64(test, kit_convert_with(&config, &report), CONVERT_OK);
}

CTEST_SUITE("convert_pass",
            {"a_fold_only_pass_reads_the_file_being_written", t_a_fold_only_pass_reads_the_file_being_written},
            {"a_pass_that_emits_nothing_adds_no_group", t_a_pass_that_emits_nothing_adds_no_group},
            {"the_pass_memory_is_part_of_the_frame_memory", t_the_pass_memory_is_part_of_the_frame_memory})
