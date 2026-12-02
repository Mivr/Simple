#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_report report;
static evhost_config config;
static evhost_config second;

static void expect_open(ctest_t *test, const evhost_config *wanted, evhost_rc expected) {
    evhost_rc result = kit_open(wanted, &report);
    CHECK_EQ_I64(test, result, expected);
    CHECK_EQ_I64(test, report.result, expected);
    CHECK_EQ_I64(test, evhost_is_open(&kit_host), expected == EVHOST_OK);
    CHECK_EQ_I64(test, kit_lock_held(), expected == EVHOST_OK);
}

static void t_open_creates_a_new_file_and_starts_both_systems(ctest_t *test) {
    uint32_t count;
    kit_reset();
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_OK);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 1);
    CHECK_EQ_U64(test, evhost_next_seq(&kit_host, FRONT), 2);
    CHECK_EQ_U64(test, evhost_next_seq(&kit_host, BACK), 2);
    CHECK_EQ_U64(test, report.records, 0);
    count = kit_walk();
    CHECK_EQ_U64(test, count, 3);
    CHECK_EQ_I64(test, kit_records[0].type, RAWFILE_OPEN);
    CHECK_EQ_I64(test, kit_records[1].kind, EV_KIND_STARTED);
    CHECK_EQ_I64(test, kit_records[2].system, BACK);
    CHECK_EQ_U64(test, evhost_synced_end(&kit_host), kit_file_size());
    CHECK(test, kit_states_match());
}

static void t_open_reopen_recovers_states_by_folding(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(5, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_job(7), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    memset(pair_front_state(), 0x7A, sizeof(desk_tally));
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_OK);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 2);
    CHECK(test, report.records >= 9);
    CHECK(test, kit_states_match());
    CHECK_EQ_U64(test, pair_front_state()->asks, 1);
    CHECK_EQ_U64(test, pair_front_state()->dones, 2);
}

static void t_open_refuses_null_host_and_config_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_open(NULL, &config, &report), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_open(&kit_host, NULL, &report), EVHOST_ARG);
    CHECK_EQ_I64(test, report.result, EVHOST_ARG);
    CHECK(test, !kit_lock_held());
}

static void t_open_refuses_a_missing_deliver_or_guard_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.outlet.deliver = NULL;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.guard = NULL;
    expect_open(test, &config, EVHOST_ARG);
}

static ports_kfs_ops_t broken_files;
static ports_lock_ops_t broken_lock;

static void t_open_refuses_a_port_table_with_a_null_entry_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    broken_files = *config.files.ops;
    broken_files.free_bytes = NULL;
    config.files.ops = &broken_files;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    broken_lock = *config.lock.ops;
    broken_lock.held = NULL;
    config.lock.ops = &broken_lock;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.wall.ops = NULL;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.random.ops = NULL;
    expect_open(test, &config, EVHOST_ARG);
}

static void t_open_refuses_unaligned_memory_tables_or_scratch_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.memory.bytes += 4;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.tables.kinds = (evplan_kind *)(void *)((unsigned char *)config.tables.kinds + 4);
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.scratch = (unsigned char *)config.scratch + 4;
    expect_open(test, &config, EVHOST_ARG);
}

static void t_open_refuses_scratch_below_the_largest_module_scratch_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.scratch_bytes = CLERK_SCRATCH_BYTES - 8;
    expect_open(test, &config, EVHOST_ARG);
    config.scratch = NULL;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.scratch_bytes = CLERK_SCRATCH_BYTES;
    expect_open(test, &config, EVHOST_OK);
}

static void t_open_refuses_a_long_or_invalid_file_name_with_arg(ctest_t *test) {
    static const char long_name[] = "abcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdef";
    static const char slash_name[] = "events/one";
    static const char dot_name[] = ".events";
    kit_reset();
    config = kit_config(&pair_application);
    config.file_name = (core_str_t){.ptr = long_name, .len = RAWFILE_MAX_NAME_BYTES + 1u};
    expect_open(test, &config, EVHOST_ARG);
    config.file_name = (core_str_t){.ptr = slash_name, .len = sizeof slash_name - 1u};
    expect_open(test, &config, EVHOST_ARG);
    config.file_name = (core_str_t){.ptr = dot_name, .len = sizeof dot_name - 1u};
    expect_open(test, &config, EVHOST_ARG);
    config.file_name = (core_str_t){.ptr = long_name, .len = 0};
    expect_open(test, &config, EVHOST_ARG);
    config.file_name = (core_str_t){.ptr = long_name, .len = RAWFILE_MAX_NAME_BYTES};
    expect_open(test, &config, EVHOST_OK);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs) > 0, 1);
}

static void t_open_refuses_bad_sizes_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES - 8;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES - 8;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.block_bytes = 1000;
    expect_open(test, &config, EVHOST_ARG);
    config.block_bytes = 256;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.group_steps = 0;
    expect_open(test, &config, EVHOST_ARG);
    config.group_steps = EVHOST_MAX_GROUP_STEPS + 1;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.refusal_limit = 0;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_application);
    config.reserve_bytes -= 1;
    expect_open(test, &config, EVHOST_ARG);
    config = kit_config(&pair_huge_application);
    expect_open(test, &config, EVHOST_ARG);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), 0);
}

static void t_open_refuses_short_memory_or_tables_with_memory(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.memory.size = evhost_memory_bytes(&config) - 1u;
    expect_open(test, &config, EVHOST_MEMORY);
    config = kit_config(&pair_application);
    config.tables.instance_cap = 1;
    expect_open(test, &config, EVHOST_MEMORY);
    config = kit_config(&pair_application);
    config.memory.size = evhost_memory_bytes(&config);
    expect_open(test, &config, EVHOST_OK);
}

static void t_open_reports_wiring_and_releases_the_lock(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_tiny_application);
    expect_open(test, &config, EVHOST_WIRING);
    CHECK_EQ_I64(test, report.wiring.finding, EVWIRE_STEP_BUDGET);
    CHECK_EQ_U64(test, report.wiring.limit, TINY_STEP_BYTES);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), 0);
}

static void t_open_refuses_a_poisoned_guard_and_a_poison_mark(ctest_t *test) {
    static const char mark[] = "events.poisoned";
    ports_kfs_t files;
    kit_reset();
    config = kit_config(&pair_application);
    kit_guard.poisoned = true;
    expect_open(test, &config, EVHOST_POISONED);
    CHECK_EQ_I64(test, report.file, RAWFILE_POISONED);
    kit_guard.poisoned = false;
    files = simfs_port(&kit_fs);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, (core_str_t){mark, sizeof mark - 1u}, "64\n", 3, 0600),
                 PORTS_KFS_OK);
    expect_open(test, &config, EVHOST_POISONED);
    CHECK(test, !kit_guard.poisoned);
}

static void t_open_refuses_a_file_group_above_the_configured_group(ctest_t *test) {
    uint64_t size;
    kit_reset();
    config = kit_config(&pair_application);
    config.group_bytes = 2 * KIT_GROUP_BYTES;
    expect_open(test, &config, EVHOST_OK);
    evhost_close(&kit_host);
    size = kit_file_size();
    config.group_bytes = KIT_GROUP_BYTES;
    expect_open(test, &config, EVHOST_GROUP);
    CHECK_EQ_U64(test, kit_file_size(), size);
}

static void t_open_refuses_a_step_budget_above_the_file_group(ctest_t *test) {
    uint64_t size;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    evhost_close(&kit_host);
    size = kit_file_size();
    config = kit_config(&pair_huge_application);
    config.group_bytes = 2 * KIT_GROUP_BYTES;
    expect_open(test, &config, EVHOST_GROUP);
    CHECK_EQ_U64(test, kit_file_size(), size);
}

static void t_open_reports_io_and_no_space_from_the_file(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}));
    expect_open(test, &config, EVHOST_IO);
    CHECK_EQ_I64(test, report.file, RAWFILE_IO);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, 32}));
    expect_open(test, &config, EVHOST_NO_SPACE);
    CHECK_EQ_I64(test, report.file, RAWFILE_NO_SPACE);
}

static void t_open_refuses_a_corrupt_file(ctest_t *test) {
    static const unsigned char junk[96] = {'S', 'I', 'M', 'P', 'L', 'E', 'E', 'X'};
    kit_reset();
    CHECK(test, kit_write_file(junk, sizeof junk));
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_CORRUPT);
    CHECK_EQ_U64(test, kit_file_size(), sizeof junk);
}

static void t_open_refuses_another_catalog_and_other_systems(ctest_t *test) {
    uint64_t size;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    evhost_close(&kit_host);
    size = kit_file_size();
    config = kit_config(&pair_forked_application);
    expect_open(test, &config, EVHOST_CATALOG);
    CHECK_EQ_I64(test, report.links, EVLINK_CATALOG);
    config = kit_config(&pair_renamed_application);
    expect_open(test, &config, EVHOST_SYSTEMS);
    CHECK_EQ_I64(test, report.links, EVLINK_SYSTEMS);
    CHECK_EQ_U64(test, kit_file_size(), size);
}

static void t_open_refuses_an_unfinished_import_with_links(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_craft_import(), RAWFILE_OK);
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_LINKS);
    CHECK_EQ_I64(test, report.links, EVLINK_IMPORT);
    CHECK_EQ_U64(test, kit_file_size(), 128);
}

static void t_open_refuses_a_record_out_of_sequence(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, WORK_JOB, 1, 3), RAWFILE_OK);
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_SEQUENCE);
    kit_reset();
    CHECK_EQ_I64(test, kit_craft_event(BACK + 1, WORK_JOB, 5, 3), RAWFILE_OK);
    expect_open(test, &config, EVHOST_SEQUENCE);
    CHECK_EQ_U64(test, report.system, BACK);
    CHECK_EQ_U64(test, report.seq, 5);
    CHECK_EQ_U64(test, report.offset, RAWFILE_HEADER_BYTES);
    kit_reset();
    CHECK_EQ_I64(test, kit_craft_event(BACK + 1, WORK_JOB, 1, 3), RAWFILE_OK);
    expect_open(test, &config, EVHOST_OK);
    CHECK_EQ_U64(test, report.records, 1);
    CHECK_EQ_U64(test, pair_back_state()->job_sum, 3);
}

static void t_open_refuses_a_record_of_a_system_the_build_lacks(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_craft_event(AUDIT + 1, WORK_JOB, 1, 3), RAWFILE_OK);
    config = kit_config(&pair_application);
    expect_open(test, &config, EVHOST_SYSTEMS);
    CHECK_EQ_U64(test, report.system, AUDIT);
}

static void t_open_refuses_a_second_writer_with_locked_touching_nothing(ctest_t *test) {
    uint64_t steps;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    second = kit_second_config(&pair_application);
    memset(second.memory.bytes, 0x3C, second.memory.size);
    memset(second.tables.kinds, 0x3C, sizeof(evplan_kind) * second.tables.kind_cap);
    steps = simfs_steps(&kit_fs);
    CHECK_EQ_I64(test, evhost_open(&kit_second, &second, &report), EVHOST_LOCKED);
    CHECK_EQ_I64(test, report.result, EVHOST_LOCKED);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK_EQ_I64(test, second.memory.bytes[0], 0x3C);
    CHECK_EQ_I64(test, second.memory.bytes[second.memory.size - 1u], 0x3C);
    CHECK_EQ_I64(test, ((unsigned char *)second.tables.kinds)[0], 0x3C);
    CHECK(test, evhost_is_open(&kit_host));
    CHECK(test, !evhost_is_open(&kit_second));
    evhost_close(&kit_host);
    config = kit_second_config(&pair_application);
    CHECK_EQ_I64(test, evhost_open(&kit_second, &config, &report), EVHOST_OK);
}

static void t_open_refuses_an_open_host_with_arg(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_ARG);
    CHECK(test, evhost_is_open(&kit_host));
}

CTEST_SUITE("evhost_open",
            {"open_creates_a_new_file_and_starts_both_systems", t_open_creates_a_new_file_and_starts_both_systems},
            {"open_reopen_recovers_states_by_folding", t_open_reopen_recovers_states_by_folding},
            {"open_refuses_null_host_and_config_with_arg", t_open_refuses_null_host_and_config_with_arg},
            {"open_refuses_a_missing_deliver_or_guard_with_arg", t_open_refuses_a_missing_deliver_or_guard_with_arg},
            {"open_refuses_a_port_table_with_a_null_entry_with_arg",
             t_open_refuses_a_port_table_with_a_null_entry_with_arg},
            {"open_refuses_unaligned_memory_tables_or_scratch_with_arg",
             t_open_refuses_unaligned_memory_tables_or_scratch_with_arg},
            {"open_refuses_scratch_below_the_largest_module_scratch_with_arg",
             t_open_refuses_scratch_below_the_largest_module_scratch_with_arg},
            {"open_refuses_a_long_or_invalid_file_name_with_arg", t_open_refuses_a_long_or_invalid_file_name_with_arg},
            {"open_refuses_bad_sizes_with_arg", t_open_refuses_bad_sizes_with_arg},
            {"open_refuses_short_memory_or_tables_with_memory", t_open_refuses_short_memory_or_tables_with_memory},
            {"open_reports_wiring_and_releases_the_lock", t_open_reports_wiring_and_releases_the_lock},
            {"open_refuses_a_poisoned_guard_and_a_poison_mark", t_open_refuses_a_poisoned_guard_and_a_poison_mark},
            {"open_refuses_a_file_group_above_the_configured_group",
             t_open_refuses_a_file_group_above_the_configured_group},
            {"open_refuses_a_step_budget_above_the_file_group", t_open_refuses_a_step_budget_above_the_file_group},
            {"open_reports_io_and_no_space_from_the_file", t_open_reports_io_and_no_space_from_the_file},
            {"open_refuses_a_corrupt_file", t_open_refuses_a_corrupt_file},
            {"open_refuses_another_catalog_and_other_systems", t_open_refuses_another_catalog_and_other_systems},
            {"open_refuses_an_unfinished_import_with_links", t_open_refuses_an_unfinished_import_with_links},
            {"open_refuses_a_record_out_of_sequence", t_open_refuses_a_record_out_of_sequence},
            {"open_refuses_a_record_of_a_system_the_build_lacks", t_open_refuses_a_record_of_a_system_the_build_lacks},
            {"open_refuses_a_second_writer_with_locked_touching_nothing",
             t_open_refuses_a_second_writer_with_locked_touching_nothing},
            {"open_refuses_an_open_host_with_arg", t_open_refuses_an_open_host_with_arg})
