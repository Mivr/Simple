#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

static rawfile g_file;
static fixture_visits g_visits;
static _Alignas(8) unsigned char g_image[512];

static rawfile_rc open_args(const rawfile_open_args *args, rawfile_opened *opened) {
    g_visits.count = 0;
    return rawfile_open(&g_file, args, opened);
}

static ports_random_err_t failing_fill(void *ctx, void *buf, size_t len) {
    (void)ctx;
    if (len > 0) memset(buf, 0x77, len);
    return PORTS_RANDOM_E_FAIL;
}

static const ports_random_ops_t failing_random_ops = {failing_fill};

static void t_open_refuses_a_poisoned_guard_before_any_io(ctest_t *test) {
    rawfile_guard guard = {true};
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, fixture_open(&g_file, &guard, &g_visits, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    CHECK(test, !fixture_exists(fixture_name()));
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_open_refuses_null_pointers(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, rawfile_open(NULL, &args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_open(&g_file, NULL, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, NULL), RAWFILE_ARG);
    args.guard = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args = fixture_args(&guard, &g_visits);
    args.files.ops = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args = fixture_args(&guard, &g_visits);
    args.buffer = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args = fixture_args(&guard, &g_visits);
    args.visit = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args = fixture_args(&guard, &g_visits);
    args.name.ptr = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
}

static void t_unaligned_buffer_or_window_is_refused(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    rawfile_cursor cursor;
    args.buffer = fixture_buffer() + 1;
    args.buffer_bytes -= 8;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args.buffer = fixture_buffer() + 4;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    CHECK(test, !rawfile_cursor_init(&cursor, fixture_group_area() + 1, RAWFILE_MIN_WINDOW_BYTES, 64));
    CHECK(test, !rawfile_cursor_init(&cursor, fixture_group_area() + 4, RAWFILE_MIN_WINDOW_BYTES, 64));
    args.buffer = fixture_buffer();
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area() + 4, 0, 64), RAWFILE_ARG);
    CHECK(test, rawfile_is_open(&g_file));
}

static void t_open_refuses_a_name_above_55_bytes(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    char name[56];
    memset(name, 'n', sizeof name);
    args.name.ptr = name;
    args.name.len = 56;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args.name.len = 0;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    args.name.len = 55;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK(test, opened.created);
}

static void t_open_refuses_an_invalid_name_as_arg(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.name = core_str_from_cstr("bad/name");
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
}

static void t_open_refuses_a_buffer_below_the_smallest_group(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.buffer_bytes = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES - 1;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args.buffer_bytes = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
}

static void t_create_refuses_a_group_max_out_of_range_or_above_the_buffer(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    CHECK(test, fixture_start());
    args.group_max = RAWFILE_MIN_GROUP_BYTES - 8;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args.group_max = RAWFILE_MAX_GROUP_BYTES + 8;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    args.group_max = FIXTURE_BIG_GROUP_MAX;
    args.buffer_bytes = FIXTURE_BIG_GROUP_MAX + RAWFILE_COMMIT_BYTES - 1;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    args.buffer_bytes = FIXTURE_BIG_GROUP_MAX + RAWFILE_COMMIT_BYTES;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_group_max(&g_file), FIXTURE_BIG_GROUP_MAX);
}

static void t_open_refuses_a_buffer_below_the_files_group_max_before_any_visit(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.group_max = FIXTURE_BIG_GROUP_MAX;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 1, 2), RAWFILE_OK);
    args.group_max = FIXTURE_GROUP_MAX;
    args.buffer_bytes = FIXTURE_BIG_GROUP_MAX + RAWFILE_COMMIT_BYTES - 8;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, g_visits.count, 0);
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_create_needs_a_random_port(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.random.ops = NULL;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    CHECK(test, !fixture_exists(fixture_name()));
}

static void t_create_reports_a_failed_random_fill_as_io(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.random.ops = &failing_random_ops;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_IO);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    CHECK(test, !fixture_exists(fixture_name()));
}

static void t_random_is_not_used_for_an_existing_file(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    args.random.ops = &failing_random_ops;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK(test, !opened.created);
    args.random.ops = NULL;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
}

static void t_create_writes_the_header_with_one_replace(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    uint16_t mode = 0;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, fixture_open(&g_file, &guard, &g_visits, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 4);
    CHECK_EQ_U64(test, simfs_fsyncs(fixture_fs()), 2);
    CHECK(test, simfs_mode(fixture_fs(), fixture_name(), &mode));
    CHECK_EQ_U64(test, mode, 0600);
    CHECK(test, opened.created && !opened.poisoned);
    CHECK_EQ_U64(test, opened.end, 64);
    CHECK_EQ_U64(test, opened.records + opened.groups + opened.torn_bytes, 0);
    CHECK(test, rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), 64);
    CHECK_EQ_U64(test, rawfile_group_max(&g_file), FIXTURE_GROUP_MAX);
}

static void t_create_with_import_writes_header_and_begun_group_in_one_replace(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.import = true;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 4);
    CHECK_EQ_U64(test, fixture_size(), 128);
    CHECK(test, opened.created);
    CHECK_EQ_U64(test, opened.records, 1);
    CHECK_EQ_U64(test, opened.groups, 1);
    CHECK_EQ_U64(test, g_visits.visits[0].type, RAWFILE_IMPORT);
    CHECK_EQ_U64(test, g_visits.visits[0].offset, 64);
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), 128);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 1, 1), RAWFILE_OK);
    CHECK(test, fixture_read(128 + FIXTURE_EVENT_BYTES + 24, g_image, 8));
    CHECK_EQ_U64(test, g_image[0], 2);
}

static void t_create_without_space_is_no_space(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, fixture_fault(SIMFS_FAULT_NO_SPACE, 10));
    CHECK_EQ_U64(test, fixture_open(&g_file, &guard, &g_visits, &opened), RAWFILE_NO_SPACE);
    CHECK(test, !fixture_exists(fixture_name()));
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_read_only_open_of_a_missing_file_is_missing(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    args.read_only = true;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_MISSING);
    CHECK(test, !fixture_exists(fixture_name()));
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), 0);
    args.import = true;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
}

static void t_import_on_existing_file_is_refused(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    uint64_t steps;
    CHECK(test, fixture_start());
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_OK);
    steps = simfs_steps(fixture_fs());
    args.import = true;
    CHECK_EQ_U64(test, open_args(&args, &opened), RAWFILE_ARG);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK_EQ_U64(test, fixture_size(), 64);
    CHECK(test, !rawfile_is_open(&g_file));
}

CTEST_SUITE("rawfile_open",
            {"open_refuses_a_poisoned_guard_before_any_io", t_open_refuses_a_poisoned_guard_before_any_io},
            {"open_refuses_null_pointers", t_open_refuses_null_pointers},
            {"unaligned_buffer_or_window_is_refused", t_unaligned_buffer_or_window_is_refused},
            {"open_refuses_a_name_above_55_bytes", t_open_refuses_a_name_above_55_bytes},
            {"open_refuses_an_invalid_name_as_arg", t_open_refuses_an_invalid_name_as_arg},
            {"open_refuses_a_buffer_below_the_smallest_group", t_open_refuses_a_buffer_below_the_smallest_group},
            {"create_refuses_a_group_max_out_of_range_or_above_the_buffer",
             t_create_refuses_a_group_max_out_of_range_or_above_the_buffer},
            {"open_refuses_a_buffer_below_the_files_group_max_before_any_visit",
             t_open_refuses_a_buffer_below_the_files_group_max_before_any_visit},
            {"create_needs_a_random_port", t_create_needs_a_random_port},
            {"create_reports_a_failed_random_fill_as_io", t_create_reports_a_failed_random_fill_as_io},
            {"random_is_not_used_for_an_existing_file", t_random_is_not_used_for_an_existing_file},
            {"create_writes_the_header_with_one_replace", t_create_writes_the_header_with_one_replace},
            {"create_with_import_writes_header_and_begun_group_in_one_replace",
             t_create_with_import_writes_header_and_begun_group_in_one_replace},
            {"create_without_space_is_no_space", t_create_without_space_is_no_space},
            {"read_only_open_of_a_missing_file_is_missing", t_read_only_open_of_a_missing_file_is_missing},
            {"import_on_existing_file_is_refused", t_import_on_existing_file_is_refused})
