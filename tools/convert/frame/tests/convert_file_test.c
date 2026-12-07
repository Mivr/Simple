#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/frame/tests/fixture_kit.h"

enum { PERSON = 21, NOW = 5000, BEGUN_GROUP_END = 128, VALUE_AT = 24, VALUE_BYTES = 8 };

static unsigned char image[KIT_FILE_MAX];

static void some_groups(void) {
    uint32_t corr;
    kit_log_note(OLD_NOTE, 0, 1, 0);
    kit_log_note(OLD_HELD, 0, 2, 0);
    corr = (uint32_t)convert_frame_kit_log_called(PERSON, NOW);
    kit_log_note(OLD_NOTE, corr, 3, 0);
    kit_log_note(OLD_POST, corr, 4, 0);
    kit_log_note(OLD_STAMPED, 0, 5, NOW + 1);
}

static uint16_t load16(const unsigned char *bytes) {
    return (uint16_t)(bytes[0] | (bytes[1] << 8));
}

static void t_the_file_is_created_with_the_begun_mark(ctest_t *test) {
    convert_report report;
    uint64_t size = 0;
    CHECK(test, convert_frame_kit_reset());
    some_groups();
    kit_log_note(OLD_NOTE, 0, AMOUNT_HIGH + 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_STR(test, report.temporary, "events.part1");
    CHECK(test, kit_file(&kit_new_fs, kit_name("events.part1"), image, &size));
    CHECK(test, size > BEGUN_GROUP_END);
    CHECK(test, convert_frame_kit_read(kit_name("events.part1")) > 1);
    CHECK_EQ_I64(test, convert_frame_kit_records[0].type, RAWFILE_IMPORT);
    CHECK_EQ_U64(test, convert_frame_kit_records[0].offset, RAWFILE_HEADER_BYTES);
    CHECK_EQ_U64(test, convert_frame_kit_records[0].bytes, 8);
    CHECK_EQ_U64(test, load16(convert_frame_kit_records[0].copy), 0);
    CHECK_EQ_U64(test, load16(convert_frame_kit_records[0].copy + 2), 1);
    CHECK_EQ_U64(test, convert_frame_kit_records[1].group, BEGUN_GROUP_END);
    CHECK(test, !kit_exists(&kit_new_fs, kit_out_name()));
}

static void t_ended_mark_last(ctest_t *test) {
    convert_report report;
    uint64_t size = 0;
    int count;
    CHECK(test, convert_frame_kit_reset());
    some_groups();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    count = convert_frame_kit_read(kit_out_name());
    CHECK(test, count > 2);
    if (count < 2) return;
    CHECK_EQ_I64(test, convert_frame_kit_records[count - 1].type, RAWFILE_IMPORT);
    CHECK_EQ_U64(test, load16(convert_frame_kit_records[count - 1].copy), FIXTURE_SYSTEMS);
    CHECK_EQ_U64(test, load16(convert_frame_kit_records[count - 1].copy + 2), 2);
    CHECK_EQ_U64(test, convert_frame_kit_records[count - 1].bytes, 8 + 8 * FIXTURE_SYSTEMS);
    CHECK(test, convert_frame_kit_records[count - 2].group < convert_frame_kit_records[count - 1].group);
    CHECK_EQ_U64(test, convert_frame_kit_records[count - 1].group, convert_frame_kit_records[count - 1].offset);
    CHECK(test, kit_file(&kit_new_fs, kit_out_name(), image, &size));
    CHECK_EQ_U64(test, size, convert_frame_kit_records[count - 1].offset + 16 + 8 + 8 * FIXTURE_SYSTEMS + RAWFILE_COMMIT_BYTES);
    CHECK(test, !kit_exists(&kit_new_fs, kit_name("events.part1")));
    CHECK_EQ_U64(test, report.groups, 8);
}

static void t_a_file_cut_before_the_ended_mark_is_refused_by_a_host(ctest_t *test) {
    convert_report report;
    ports_kfs_t files = simfs_port(&kit_new_fs);
    evreplay_report replayed;
    int count;
    CHECK(test, convert_frame_kit_reset());
    some_groups();
    kit_log_note(OLD_NOTE, 0, AMOUNT_HIGH + 1, 0);
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_I64(test, kit_host_open(kit_name("events.part1")), EVHOST_LINKS);
    CHECK(test, convert_frame_kit_reset());
    some_groups();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    count = convert_frame_kit_read(kit_out_name());
    CHECK(test, count > 2);
    if (count < 2) return;
    CHECK_EQ_I64(test, files.ops->truncate(files.ctx, kit_out_name(), convert_frame_kit_records[count - 1].offset), PORTS_KFS_OK);
    CHECK_EQ_I64(test, kit_replay(kit_out_name(), false, &replayed), EVREPLAY_IMPORT);
    CHECK_EQ_I64(test, kit_host_open(kit_out_name()), EVHOST_LINKS);
}

static void t_the_result_replays_same(ctest_t *test) {
    convert_report report;
    evreplay_report replayed;
    CHECK(test, convert_frame_kit_reset());
    some_groups();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    memset(fixture_book_state(), 0, sizeof(fixture_book));
    memset(fixture_wall_state(), 0, sizeof(fixture_wall));
    CHECK_EQ_I64(test, kit_replay(kit_out_name(), false, &replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.imported, report.events + report.deliveries);
    CHECK_EQ_U64(test, replayed.steps, 0);
    CHECK_EQ_U64(test, fixture_book_state()->noted, 4);
    CHECK_EQ_I64(test, fixture_book_state()->total, 1 + 2 + 3 + 5);
    CHECK_EQ_U64(test, fixture_book_state()->calls, 1);
    CHECK_EQ_U64(test, fixture_wall_state()->noted, 4);
    CHECK_EQ_U64(test, fixture_wall_state()->posted, 1);
    CHECK_EQ_U64(test, fixture_wall_state()->calls, 1);
    CHECK_EQ_I64(test, kit_host_open(kit_out_name()), EVHOST_OK);
}

static bool holds(const unsigned char *bytes, uint32_t count, const unsigned char *value) {
    for (uint32_t position = 0; position + VALUE_BYTES <= count; position++) {
        if (memcmp(bytes + position, value, VALUE_BYTES) == 0) return true;
    }
    return false;
}

static void t_no_raw_file_bytes_in_any_event(ctest_t *test) {
    convert_report report;
    uint64_t size = 0;
    int count;
    CHECK(test, convert_frame_kit_reset());
    kit_map.figures = true;
    some_groups();
    CHECK_EQ_I64(test, convert_frame_kit_convert(&report), CONVERT_OK);
    CHECK(test, kit_file(&kit_new_fs, kit_out_name(), image, &size));
    count = convert_frame_kit_read(kit_out_name());
    CHECK(test, count > 2);
    for (int index = 0; index < count; index++) {
        const kit_record *record = &convert_frame_kit_records[index];
        uint32_t bytes = record->bytes < KIT_COPY_BYTES ? record->bytes : KIT_COPY_BYTES;
        CHECK(test, record->bytes <= KIT_COPY_BYTES);
        CHECK(test, !holds(record->copy, bytes, image + VALUE_AT));
        CHECK(test, !holds(record->copy, bytes, image));
    }
}

CTEST_SUITE("convert_file", {"the_file_is_created_with_the_begun_mark", t_the_file_is_created_with_the_begun_mark},
            {"ended_mark_last", t_ended_mark_last},
            {"a_file_cut_before_the_ended_mark_is_refused_by_a_host",
             t_a_file_cut_before_the_ended_mark_is_refused_by_a_host},
            {"the_result_replays_same", t_the_result_replays_same},
            {"no_raw_file_bytes_in_any_event", t_no_raw_file_bytes_in_any_event})
