#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"

enum { STORE_BYTES = 65536, FILE_SLOTS = 4, DATA_CAP = 1024, BUF_BYTES = 64, LIST_CAP = 4, SENTINEL = 0x5A };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static simfs_t g_fs;
static ports_kfs_t g_port;

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool start(void) {
    if (simfs_storage_bytes(FILE_SLOTS, DATA_CAP) > STORE_BYTES) {
        return false;
    }
    if (!simfs_init(&g_fs, g_store, sizeof g_store, FILE_SLOTS, DATA_CAP)) {
        return false;
    }
    g_port = simfs_port(&g_fs);
    return true;
}

static bool arm(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {kind, arg};
    return simfs_fault(&g_fs, &fault);
}

static ports_kfs_err_t put(const char *name, const char *text) {
    return g_port.ops->replace(g_port.ctx, text_of(name), text, strlen(text), 0644);
}

static ports_kfs_err_t add(const char *name, const char *text) {
    return g_port.ops->append_sync(g_port.ctx, text_of(name), text, strlen(text));
}

static ports_kfs_err_t cut(const char *name, uint64_t size) {
    return g_port.ops->truncate(g_port.ctx, text_of(name), size);
}

static bool content_is(const char *name, const char *want) {
    char buf[BUF_BYTES];
    size_t size = 0;
    return g_port.ops->read_all(g_port.ctx, text_of(name), buf, sizeof buf, &size) == PORTS_KFS_OK &&
           size == strlen(want) && memcmp(buf, want, size) == 0;
}

static bool start_dead(void) {
    return start() && put("data", "old-bytes") == PORTS_KFS_OK && arm(SIMFS_FAULT_DIE, 1) &&
           add("data", "+more") == PORTS_KFS_E_IO;
}

static bool is_dead(void) {
    size_t size = 0;
    return g_port.ops->read_all(g_port.ctx, text_of("data"), NULL, 0, &size) == PORTS_KFS_E_IO;
}

static void check_reads_fail(ctest_t *test) {
    unsigned char buf[BUF_BYTES];
    size_t size = SENTINEL;
    memset(buf, SENTINEL, sizeof buf);
    CHECK_EQ_I64(test, g_port.ops->read_all(g_port.ctx, text_of("data"), buf, sizeof buf, &size), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->read_at(g_port.ctx, text_of("data"), 0, buf, sizeof buf, &size), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->read_all(g_port.ctx, text_of("absent"), buf, sizeof buf, &size), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, size, SENTINEL);
    CHECK_EQ_U64(test, buf[0], SENTINEL);
}

static void check_listing_and_space_fail(ctest_t *test) {
    ports_kfs_dirent_t entries[LIST_CAP];
    uint32_t count = SENTINEL;
    bool more = true;
    uint64_t free_bytes = SENTINEL;
    CHECK_EQ_I64(test, g_port.ops->list(g_port.ctx, text_of(""), entries, LIST_CAP, &count, &more), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->free_bytes(g_port.ctx, &free_bytes), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, count, SENTINEL);
    CHECK(test, more);
    CHECK_EQ_U64(test, free_bytes, SENTINEL);
}

static void check_writes_fail(ctest_t *test) {
    CHECK_EQ_I64(test, put("data", "replaced"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, put("other", "created"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, add("data", "appended"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, add("data", ""), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, cut("data", 0), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->remove(g_port.ctx, text_of("data")), PORTS_KFS_E_IO);
}

static void t_every_call_after_die_fails_with_no_effect_and_no_steps(ctest_t *test) {
    uint64_t steps;
    uint64_t fsyncs;
    CHECK(test, start_dead());
    steps = simfs_steps(&g_fs);
    fsyncs = simfs_fsyncs(&g_fs);
    check_reads_fail(test);
    check_listing_and_space_fail(test);
    check_writes_fail(test);
    CHECK_EQ_U64(test, simfs_steps(&g_fs), steps);
    CHECK_EQ_U64(test, simfs_fsyncs(&g_fs), fsyncs);
    CHECK(test, simfs_revive(&g_fs));
    CHECK(test, content_is("data", "old-bytes"));
    CHECK_EQ_I64(test, g_port.ops->read_all(g_port.ctx, text_of("other"), NULL, 0, &(size_t){0}), PORTS_KFS_E_NOT_FOUND);
}

static void t_calls_with_bad_arguments_after_die_also_fail_with_io(ctest_t *test) {
    uint32_t count = 0;
    bool more = false;
    CHECK(test, start_dead());
    CHECK_EQ_I64(test, g_port.ops->read_all(g_port.ctx, text_of("data"), NULL, 0, NULL), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->read_at(g_port.ctx, text_of("data"), 0, NULL, 0, NULL), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, put(".hidden", "x-bytes"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, cut("data", 1000), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, cut("absent", 0), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->list(g_port.ctx, text_of(""), NULL, 0, &count, &more), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, g_port.ops->free_bytes(g_port.ctx, NULL), PORTS_KFS_E_IO);
}

static void t_die_with_zero_count_is_refused(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, !arm(SIMFS_FAULT_DIE, 0));
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_OK);
    CHECK(test, content_is("data", "old-bytes+more"));
}

static void t_die_armed_in_one_call_fires_in_a_later_one(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_DIE, 4));
    CHECK_EQ_I64(test, add("data", "+one"), PORTS_KFS_OK);
    CHECK(test, !is_dead());
    CHECK_EQ_I64(test, add("data", "+two"), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, simfs_steps(&g_fs), 8);
    CHECK(test, is_dead());
    CHECK(test, simfs_revive(&g_fs));
    CHECK(test, content_is("data", "old-bytes+one+two"));
}

static void t_call_failing_before_its_first_step_leaves_die_armed(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, put(".hidden", "x-bytes"), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(test, g_port.ops->append_sync(g_port.ctx, text_of("data"), NULL, 1), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(test, cut("absent", 0), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(test, cut("data", 1000), PORTS_KFS_E_ARG);
    CHECK(test, arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_E_NO_SPACE);
    CHECK(test, arm(SIMFS_FAULT_NO_SPACE, DATA_CAP));
    CHECK_EQ_U64(test, simfs_steps(&g_fs), 4);
    CHECK(test, !is_dead());
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_E_IO);
    CHECK_EQ_U64(test, simfs_steps(&g_fs), 5);
    CHECK(test, is_dead());
}

static void t_fault_while_dead_arms_nothing_and_returns_false(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK(test, start_dead());
    CHECK(test, !arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK(test, !arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(test, !arm(SIMFS_FAULT_RENAME_IO, 1));
    CHECK(test, !arm(SIMFS_FAULT_TORN_APPEND, 0));
    CHECK(test, !arm(SIMFS_FAULT_CRASH, 1));
    CHECK(test, !arm(SIMFS_FAULT_DIE, 1));
    CHECK(test, simfs_revive(&g_fs));
    CHECK_EQ_I64(test, g_port.ops->free_bytes(g_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, DATA_CAP - strlen("old-bytes"));
    CHECK_EQ_I64(test, put("data", "new-bytes"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_OK);
    CHECK(test, content_is("data", "new-bytes+more"));
}

static void t_fault_none_does_not_revive(ctest_t *test) {
    CHECK(test, start_dead());
    CHECK(test, !arm(SIMFS_FAULT_NONE, 0));
    CHECK(test, is_dead());
    CHECK_EQ_I64(test, put("data", "new-bytes"), PORTS_KFS_E_IO);
}

static void t_fault_none_disarms_an_armed_die(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, arm(SIMFS_FAULT_DIE, 1));
    CHECK(test, arm(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, !is_dead());
}

static void t_revive_makes_calls_work_on_the_durable_state(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_DIE, 3));
    CHECK_EQ_I64(test, put("data", "new-bytes"), PORTS_KFS_E_IO);
    CHECK(test, simfs_revive(&g_fs));
    CHECK(test, !is_dead());
    CHECK(test, content_is("data", "old-bytes"));
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_OK);
    CHECK(test, content_is("data", "old-bytes+more"));
}

static void t_revive_disarms_every_fault(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK(test, start());
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_FSYNC_IO, 2) && arm(SIMFS_FAULT_RENAME_IO, 1) && arm(SIMFS_FAULT_CRASH, 2));
    CHECK(test, arm(SIMFS_FAULT_TORN_APPEND, 0) && arm(SIMFS_FAULT_NO_SPACE, 20) && arm(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, cut("data", 3), PORTS_KFS_E_IO);
    CHECK(test, simfs_revive(&g_fs));
    CHECK_EQ_I64(test, g_port.ops->free_bytes(g_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, DATA_CAP - strlen("old-bytes"));
    CHECK_EQ_I64(test, put("data", "new-bytes"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, add("data", "+more"), PORTS_KFS_OK);
    CHECK_EQ_I64(test, cut("data", 3), PORTS_KFS_OK);
    CHECK(test, content_is("data", "new"));
}

static void t_revive_returns_false_for_null_and_uninitialised(ctest_t *test) {
    simfs_t blank;
    memset(&blank, 0, sizeof blank);
    CHECK(test, !simfs_revive(NULL));
    CHECK(test, !simfs_revive(&blank));
}

static void t_revive_of_a_live_simfs_disarms_and_returns_true(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, arm(SIMFS_FAULT_DIE, 1));
    CHECK(test, simfs_revive(&g_fs));
    CHECK_EQ_I64(test, put("data", "old-bytes"), PORTS_KFS_OK);
    CHECK(test, content_is("data", "old-bytes"));
}

static void t_revive_keeps_files_modes_and_counters(ctest_t *test) {
    uint16_t mode = 0;
    uint64_t steps;
    CHECK(test, start_dead());
    steps = simfs_steps(&g_fs);
    CHECK(test, simfs_mode(&g_fs, text_of("data"), &mode));
    CHECK_EQ_U64(test, mode, 0644);
    CHECK(test, simfs_revive(&g_fs));
    CHECK_EQ_U64(test, simfs_steps(&g_fs), steps);
    CHECK_EQ_U64(test, simfs_fsyncs(&g_fs), 2);
    CHECK(test, content_is("data", "old-bytes"));
}

static void t_init_clears_the_dead_state(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK(test, start_dead());
    CHECK(test, start());
    CHECK(test, !is_dead());
    CHECK_EQ_U64(test, simfs_steps(&g_fs), 0);
    CHECK_EQ_I64(test, g_port.ops->free_bytes(g_port.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, DATA_CAP);
    CHECK_EQ_I64(test, put("data", "new-bytes"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_DIE, 1));
}

static void t_die_two_after_torn_append_keeps_the_torn_bytes(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_I64(test, add("log", "abc"), PORTS_KFS_OK);
    CHECK(test, arm(SIMFS_FAULT_TORN_APPEND, 2) && arm(SIMFS_FAULT_DIE, 2));
    CHECK_EQ_I64(test, add("log", "defgh"), PORTS_KFS_E_IO);
    CHECK(test, !is_dead());
    CHECK_EQ_I64(test, cut("log", 3), PORTS_KFS_E_IO);
    CHECK_EQ_I64(test, cut("log", 3), PORTS_KFS_E_IO);
    CHECK(test, simfs_revive(&g_fs));
    CHECK(test, content_is("log", "abcde"));
}

CTEST_SUITE("simfs_die",
            {"every_call_after_die_fails_with_no_effect_and_no_steps",
             t_every_call_after_die_fails_with_no_effect_and_no_steps},
            {"calls_with_bad_arguments_after_die_also_fail_with_io", t_calls_with_bad_arguments_after_die_also_fail_with_io},
            {"die_with_zero_count_is_refused", t_die_with_zero_count_is_refused},
            {"die_armed_in_one_call_fires_in_a_later_one", t_die_armed_in_one_call_fires_in_a_later_one},
            {"call_failing_before_its_first_step_leaves_die_armed", t_call_failing_before_its_first_step_leaves_die_armed},
            {"fault_while_dead_arms_nothing_and_returns_false", t_fault_while_dead_arms_nothing_and_returns_false},
            {"fault_none_does_not_revive", t_fault_none_does_not_revive},
            {"fault_none_disarms_an_armed_die", t_fault_none_disarms_an_armed_die},
            {"revive_makes_calls_work_on_the_durable_state", t_revive_makes_calls_work_on_the_durable_state},
            {"revive_disarms_every_fault", t_revive_disarms_every_fault},
            {"revive_returns_false_for_null_and_uninitialised", t_revive_returns_false_for_null_and_uninitialised},
            {"revive_of_a_live_simfs_disarms_and_returns_true", t_revive_of_a_live_simfs_disarms_and_returns_true},
            {"revive_keeps_files_modes_and_counters", t_revive_keeps_files_modes_and_counters},
            {"init_clears_the_dead_state", t_init_clears_the_dead_state},
            {"die_two_after_torn_append_keeps_the_torn_bytes", t_die_two_after_torn_append_keeps_the_torn_bytes})
