#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/sweep/sweep_program.h"
#include "tools/parity/sweep/tests/sweepkit.h"

enum { PATH_BYTES = 512, READ_BYTES = 262144 };

static char missing[PATH_BYTES];
static char list_path[PATH_BYTES];
static char directory[PATH_BYTES];
static char case_path[PATH_BYTES];
static char read_room[READ_BYTES];
static char report_room[4096];

static bool write_bytes(const char *path, core_str_t bytes) {
    FILE *stream = fopen(path, "wb");
    bool complete;
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(bytes.ptr, 1, bytes.len, stream) == bytes.len;
    return fclose(stream) == 0 && complete;
}

static bool prepare(void) {
    const char *base = getenv("TMPDIR");
    int listed = snprintf(list_path, PATH_BYTES, "%s/sweep_list.json", base == NULL ? "/tmp" : base);
    int placed = snprintf(directory, PATH_BYTES, "%s", base == NULL ? "/tmp" : base);
    return listed > 0 && listed < PATH_BYTES && placed > 0 && placed < PATH_BYTES && write_bytes(list_path, sweepkit_golden());
}

static sweep_exit run(const char *list, const char *target) {
    char *arguments[3] = {"parity_sweep", (char *)(uintptr_t)list, (char *)(uintptr_t)target};
    core_buf_t report;
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return SWEEP_EXIT_USAGE;
    }
    return sweep_program(3, arguments, &report);
}

static size_t read_case(const char *name) {
    FILE *stream;
    size_t length;
    int printed = snprintf(case_path, PATH_BYTES, "%s/%s.case", directory, name);
    if (printed < 0 || printed >= PATH_BYTES) {
        return 0;
    }
    stream = fopen(case_path, "rb");
    if (stream == NULL) {
        return 0;
    }
    length = fread(read_room, 1, sizeof read_room - 1u, stream);
    read_room[length] = '\0';
    return fclose(stream) == 0 ? length : 0;
}

static void t_the_program_writes_one_file_per_action(ctest_t *test) {
    const char *expected;
    CHECK(test, prepare());
    CHECK_EQ_I64(test, run(list_path, directory), SWEEP_EXIT_OK);
    expected = sweepkit_case("cash.void");
    CHECK(test, expected != NULL && read_case("cash.void") == strlen(expected));
    CHECK_EQ_STR(test, read_room, expected);
    CHECK(test, read_case("people.add") > 0);
    CHECK(test, read_case("labour.export") > 0);
}

static void t_the_program_refuses_what_it_cannot_use(ctest_t *test) {
    char *usage[2] = {"parity_sweep", "x"};
    core_buf_t report;
    CHECK(test, prepare() && core_buf_init(&report, report_room, sizeof report_room));
    CHECK_EQ_I64(test, sweep_program(2, usage, &report), SWEEP_EXIT_USAGE);
    CHECK_EQ_I64(test, run("/nonexistent-dir/list.json", directory), SWEEP_EXIT_USAGE);
    CHECK(test, snprintf(missing, sizeof missing, "%s/no_such_directory", directory) > 0);
    CHECK_EQ_I64(test, run(list_path, missing), SWEEP_EXIT_USAGE);
}

static void t_the_program_refuses_a_list_it_cannot_read(ctest_t *test) {
    CHECK(test, prepare());
    CHECK(test, write_bytes(list_path, core_str_from_cstr("{\"result\":{\"tools\":7}}")));
    CHECK_EQ_I64(test, run(list_path, directory), SWEEP_EXIT_FAIL);
}

CTEST_SUITE("sweep_program", {"the_program_writes_one_file_per_action", t_the_program_writes_one_file_per_action},
            {"the_program_refuses_what_it_cannot_use", t_the_program_refuses_what_it_cannot_use},
            {"the_program_refuses_a_list_it_cannot_read", t_the_program_refuses_a_list_it_cannot_read})
