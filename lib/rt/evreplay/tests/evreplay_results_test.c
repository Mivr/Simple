#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { OPEN_NAME_AT = 32, OPEN_HEAD_AT = 104, RECORD_SYSTEM_AT = 8, RECORD_KIND_AT = 20, RECORD_SEQ_AT = 24 };
enum { RECORD_CAUSE_AT = 32, PAYLOAD_AT = 48, MARK_RESERVED_AT = PAYLOAD_AT + 10 };

static evreplay_report report;

static evreplay_rc replay_clean(void) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    return replay_kit_replay(&config, &report);
}

static void put32(unsigned char *bytes, uint32_t value) {
    uint32_t index;
    for (index = 0; index < 4; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static bool header_file(uint32_t group_max) {
    unsigned char header[RAWFILE_HEADER_BYTES];
    memset(header, 0, sizeof header);
    memcpy(header, "SIMPLEEV", 8);
    put32(header + 8, 1);
    put32(header + 12, RAWFILE_HEADER_BYTES);
    put32(header + 16, group_max);
    put32(header + 20, RAWFILE_FRAME_BYTES);
    header[24] = 0x77;
    put32(header + 60, rawfile_crc32c(header, 60));
    return kit_file_replace(header, sizeof header);
}

static void t_arg_for_null_and_bad_configuration(ctest_t *test) {
    evreplay_config config;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    CHECK_EQ_I64(test, evreplay_run(NULL, &config, &report), EVREPLAY_ARG);
    CHECK_EQ_I64(test, report.result, EVREPLAY_ARG);
    CHECK_EQ_I64(test, evreplay_run(kit_replayed(), NULL, &report), EVREPLAY_ARG);
    CHECK_EQ_I64(test, evreplay_run(kit_replayed(), NULL, NULL), EVREPLAY_ARG);
    config.memory = kit_memory() + 4;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    config = evreplay_kit_config(&replay_app);
    config.guard = NULL;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    config = evreplay_kit_config(&replay_app);
    config.file_name = core_str_from_cstr("a-name-that-is-longer-than-fifty-five-bytes-of-file-name-text");
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    config.file_name = core_str_from_cstr("");
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    config = evreplay_kit_config(&replay_app);
    config.scratch = kit_memory() + 1;
    config.scratch_bytes = 8;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    config = evreplay_kit_config(&replay_app);
    config.window_bytes = 100;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
}

static void t_arg_for_a_file_whose_groups_exceed_group_bytes(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    CHECK(test, replay_kit_start());
    CHECK(test, header_file(KIT_GROUP_BYTES + 8u));
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_ARG);
    CHECK(test, header_file(KIT_GROUP_BYTES));
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, 0);
}

static void t_memory_below_need_is_memory(ctest_t *test) {
    evreplay_config config;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    config.memory_bytes = evreplay_memory_bytes(&config) - 8u;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_MEMORY);
    config = evreplay_kit_config(&replay_app);
    config.tables.kind_cap = 2;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_MEMORY);
}

static void t_wiring_failure_is_wiring(ctest_t *test) {
    evreplay_config config;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app_broken);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_WIRING);
    CHECK_EQ_I64(test, report.wiring.finding, EVWIRE_ROUTE);
}

static void t_missing_file_is_missing(ctest_t *test) {
    evreplay_config config = evreplay_kit_config(&replay_app);
    CHECK(test, replay_kit_start());
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_MISSING);
    CHECK_EQ_U64(test, replay_kit_file_size(), 0);
}

static void t_poisoned_guard_is_poisoned(ctest_t *test) {
    evreplay_config config;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    evreplay_kit_guard()->poisoned = true;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_POISONED);
}

static const unsigned char *vanishing_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    ports_kfs_t port = kit_port();
    (void)port.ops->remove(port.ctx, evreplay_kit_name());
    return kit_blob_window(context, hash, bytes);
}

static bool blob_then_more(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask first = kit_blob_ask(1);
    kit_ask second = kit_ask_of(2, 20, ASK_FORWARD);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    setup.group_steps = 1;
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&first) || !host_push(&second)) return false;
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static void t_read_failure_is_io(ctest_t *test) {
    evreplay_config config;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    config.files = simfs_port(NULL);
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_IO);
    CHECK(test, blob_then_more());
    config = evreplay_kit_config(&replay_app);
    config.blobs = kit_blob_window;
    config.blob_context = kit_blob_bytes();
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_SAME);
    config.blobs = vanishing_window;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &report), EVREPLAY_IO);
    CHECK(test, report.records > 0);
}

static void t_damaged_record_is_corrupt(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 0}, &record));
    CHECK(test, kit_raw_change(record.offset + PAYLOAD_AT, 0x04));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_CORRUPT);
}

static void t_catalog_head_changed_is_catalog(ctest_t *test) {
    CHECK(test, kit_clean_file());
    CHECK(test, kit_seal_change(RAWFILE_HEADER_BYTES + OPEN_HEAD_AT, 0x20));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_CATALOG);
    CHECK_EQ_I64(test, report.links, EVLINK_CATALOG);
    CHECK_EQ_U64(test, report.offset, RAWFILE_HEADER_BYTES);
}

static void t_system_name_changed_is_systems(ctest_t *test) {
    CHECK(test, kit_clean_file());
    CHECK(test, kit_seal_change(RAWFILE_HEADER_BYTES + OPEN_NAME_AT, 0x01));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_SYSTEMS);
    CHECK_EQ_I64(test, report.links, EVLINK_SYSTEMS);
}

static void t_record_of_a_system_outside_the_build_is_systems(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0}, &record));
    CHECK(test, kit_seal_change(record.offset + RECORD_SYSTEM_AT, 0x02));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_SYSTEMS);
    CHECK_EQ_U64(test, report.offset, record.offset);
}

static void t_stored_record_out_of_sequence_is_sequence(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 0}, &record));
    CHECK(test, kit_seal_change(record.offset + RECORD_SEQ_AT, 0x01));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_SEQUENCE);
    CHECK_EQ_U64(test, report.offset, record.offset);
    CHECK_EQ_U64(test, report.system, TALLY);
}

static void t_kind_without_entry_or_bad_layout_is_sequence(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, TALLY_MARK, 0}, &record));
    CHECK(test, kit_seal_change(record.offset + MARK_RESERVED_AT, 0x01));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_SEQUENCE);
    CHECK_EQ_U64(test, report.offset, record.offset);
    CHECK(test, kit_clean_file());
    CHECK(test, kit_seal_change(record.offset + RECORD_KIND_AT, 0x10));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_SEQUENCE);
    CHECK_EQ_U64(test, report.offset, record.offset);
}

static void t_record_that_is_not_an_input_where_a_step_starts_is_orphan(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, EV_KIND_STARTED, 0}, &record));
    CHECK(test, kit_seal_change(record.offset + RECORD_CAUSE_AT, 0x03));
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_ORPHAN);
    CHECK_EQ_U64(test, report.offset, record.offset);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.step_seq, record.head.seq);
}

static void t_input_kind_this_build_does_not_take_is_orphan(ctest_t *test) {
    desk_reply reply = {5, 6};
    uint64_t offset;
    CHECK(test, kit_clean_file());
    CHECK(test, conv_reopen());
    offset = conv_offset();
    CHECK(test, conv_event(FRONT, DESK_REPLY, 0, kit_bytes(&reply, sizeof reply)));
    CHECK(test, conv_commit());
    CHECK_EQ_I64(test, replay_clean(), EVREPLAY_ORPHAN);
    CHECK_EQ_U64(test, report.offset, offset);
    CHECK_EQ_U64(test, report.system, FRONT);
}

CTEST_SUITE("evreplay_results", {"arg_for_null_and_bad_configuration", t_arg_for_null_and_bad_configuration},
            {"arg_for_a_file_whose_groups_exceed_group_bytes", t_arg_for_a_file_whose_groups_exceed_group_bytes},
            {"memory_below_need_is_memory", t_memory_below_need_is_memory},
            {"wiring_failure_is_wiring", t_wiring_failure_is_wiring},
            {"missing_file_is_missing", t_missing_file_is_missing},
            {"poisoned_guard_is_poisoned", t_poisoned_guard_is_poisoned},
            {"read_failure_is_io", t_read_failure_is_io},
            {"damaged_record_is_corrupt", t_damaged_record_is_corrupt},
            {"catalog_head_changed_is_catalog", t_catalog_head_changed_is_catalog},
            {"system_name_changed_is_systems", t_system_name_changed_is_systems},
            {"record_of_a_system_outside_the_build_is_systems", t_record_of_a_system_outside_the_build_is_systems},
            {"stored_record_out_of_sequence_is_sequence", t_stored_record_out_of_sequence_is_sequence},
            {"kind_without_entry_or_bad_layout_is_sequence", t_kind_without_entry_or_bad_layout_is_sequence},
            {"record_that_is_not_an_input_where_a_step_starts_is_orphan",
             t_record_that_is_not_an_input_where_a_step_starts_is_orphan},
            {"input_kind_this_build_does_not_take_is_orphan", t_input_kind_this_build_does_not_take_is_orphan})
