#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum { FILE_COPY_BYTES = 256 * 1024 };

static evhost_config config;
static evhost_report report;
static unsigned char file_copy[FILE_COPY_BYTES];

static void open_with_asks(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(11, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(12, ACT_ORDER), EVHOST_OK);
}

static void expect_stopped(ctest_t *test) {
    uint32_t bytes = 7;
    uint64_t steps = simfs_steps(&kit_fs);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK_EQ_I64(test, kit_ask(13, ACT_REPLY), EVHOST_NOT_OPEN);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_NOT_OPEN);
    CHECK(test, evhost_state(&kit_host, FRONT, 0, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, evhost_next_seq(&kit_host, FRONT), 0);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 0);
    CHECK_EQ_U64(test, evhost_synced_end(&kit_host), 0);
    CHECK_EQ_U64(test, evhost_selector(&kit_host, FRONT, "desk.tally"), EVHOST_NONE);
    evhost_close(&kit_host);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
}

static void expect_recovers(ctest_t *test, uint64_t size) {
    kit_guard.poisoned = false;
    CHECK_EQ_U64(test, kit_file_size(), size);
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, 0);
    CHECK_EQ_U64(test, pair_front_state()->asks, 0);
    CHECK(test, kit_states_match());
}

static void sync_failure_case(ctest_t *test, uint64_t fsync) {
    uint64_t size;
    open_with_asks(test);
    size = kit_file_size();
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, fsync}));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IO);
    CHECK_EQ_U64(test, kit_outlet.count, 0);
    expect_stopped(test);
    expect_recovers(test, size);
}

static void t_fail_records_sync_failure_stops_the_host_for_good(ctest_t *test) {
    sync_failure_case(test, 1);
}

static void t_fail_commit_sync_failure_stops_the_host_for_good(ctest_t *test) {
    sync_failure_case(test, 2);
}

static void t_fail_no_space_stops_the_host_for_good(ctest_t *test) {
    uint64_t size;
    open_with_asks(test);
    size = kit_file_size();
    config = kit_config(&pair_application);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, size + 40}));
    kit_tearing.free_claimed = UINT32_MAX;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_NO_SPACE);
    expect_stopped(test);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    kit_tearing.free_claimed = 0;
    expect_recovers(test, size);
}

static void t_fail_failed_truncate_poisons_the_guard_and_the_disk(ctest_t *test) {
    rawfile_guard fresh = {.poisoned = false};
    ports_kfs_t files;
    static const char name[] = "events";
    open_with_asks(test);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_TORN_APPEND, 20}));
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IO);
    CHECK(test, kit_guard.poisoned);
    expect_stopped(test);
    config = kit_config(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_POISONED);
    config.guard = &fresh;
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_POISONED);
    CHECK(test, !kit_lock_held());
    files = simfs_port(&kit_fs);
    CHECK_EQ_I64(test, rawfile_unpoison(files, (core_str_t){name, sizeof name - 1u}), RAWFILE_OK);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.torn_bytes, 20);
    CHECK(test, kit_states_match());
}

static void t_fail_damaged_link_record_closes_the_host_with_corrupt(ctest_t *test) {
    uint64_t size = 0;
    uint32_t count;
    uint64_t position = 0;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(12, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    count = kit_walk();
    for (uint32_t index = 0; index < count; index++) {
        if (kit_records[index].kind == DESK_ORDER) position = kit_records[index].offset;
    }
    CHECK(test, position > 0 && kit_read_file(file_copy, sizeof file_copy, &size));
    file_copy[position + 48] ^= 0x40;
    CHECK(test, kit_write_file(file_copy, size));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_CORRUPT);
    expect_stopped(test);
}

static void t_fail_close_is_idempotent_and_releases_the_lock(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, kit_lock_held());
    evhost_close(&kit_host);
    CHECK(test, !kit_lock_held());
    evhost_close(&kit_host);
    evhost_close(NULL);
    expect_stopped(test);
}

static void t_fail_dead_storage_at_run_is_io(ctest_t *test) {
    open_with_asks(test);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IO);
    expect_stopped(test);
    CHECK(test, simfs_revive(&kit_fs));
}

CTEST_SUITE("evhost_fail",
            {"fail_records_sync_failure_stops_the_host_for_good", t_fail_records_sync_failure_stops_the_host_for_good},
            {"fail_commit_sync_failure_stops_the_host_for_good", t_fail_commit_sync_failure_stops_the_host_for_good},
            {"fail_no_space_stops_the_host_for_good", t_fail_no_space_stops_the_host_for_good},
            {"fail_failed_truncate_poisons_the_guard_and_the_disk",
             t_fail_failed_truncate_poisons_the_guard_and_the_disk},
            {"fail_damaged_link_record_closes_the_host_with_corrupt",
             t_fail_damaged_link_record_closes_the_host_with_corrupt},
            {"fail_close_is_idempotent_and_releases_the_lock", t_fail_close_is_idempotent_and_releases_the_lock},
            {"fail_dead_storage_at_run_is_io", t_fail_dead_storage_at_run_is_io})
