#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new_program.h"
#include "tools/bench/phase3/small_raw.h"

enum { PATH_BYTES = 512 };

static char path_room[PATH_BYTES];
static char output_room[PHASE3_NEW_OUTPUT_BYTES];
static core_buf_t output;

static const char *saved_file(void) {
    const char *directory = getenv("TMPDIR");
    FILE *stream;
    bool complete;
    int written = snprintf(path_room, sizeof path_room, "%s/phase3_small.raw", directory == NULL ? "." : directory);
    if (written < 0 || written >= PATH_BYTES) {
        return "";
    }
    stream = fopen(path_room, "wb");
    if (stream == NULL) {
        return "";
    }
    complete = fwrite(phase3_small_raw, 1, phase3_small_raw_len, stream) == phase3_small_raw_len;
    return fclose(stream) == 0 && complete ? path_room : "";
}

static phase3_new_exit run_program(int count, const char *const *words) {
    char *arguments[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
    for (int index = 0; index < count && index < 6; index++) {
        arguments[index] = (char *)(uintptr_t)words[index];
    }
    if (!core_buf_init(&output, output_room, sizeof output_room)) {
        return PHASE3_NEW_EXIT_USAGE;
    }
    return phase3_new_program(count, arguments, &output);
}

static void t_plan_prints_the_plan(ctest_t *test) {
    static const char *const words[] = {"phase3_new", "plan"};
    CHECK_EQ_I64(test, run_program(2, words), PHASE3_NEW_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("system 1 venue ")));
}

static void t_replay_reads_the_file_it_is_given(ctest_t *test) {
    const char *words[] = {"phase3_new", "replay", saved_file(), "fold", "2"};
    CHECK_EQ_I64(test, run_program(5, words), PHASE3_NEW_EXIT_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&output), "replay fold rounds 2 bytes 417576 records 1801 result 0\n");
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    static const char *const no_command[] = {"phase3_new"};
    static const char *const bad_pass[] = {"phase3_new", "replay", "x", "twice", "1"};
    static const char *const bad_rounds[] = {"phase3_new", "replay", "x", "fold", "1x"};
    static const char *const missing[] = {"phase3_new", "replay", "/nonexistent/events.raw", "fold", "1"};
    CHECK_EQ_I64(test, run_program(1, no_command), PHASE3_NEW_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(5, bad_pass), PHASE3_NEW_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(5, bad_rounds), PHASE3_NEW_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(5, missing), PHASE3_NEW_EXIT_USAGE);
    CHECK_EQ_I64(test, phase3_new_program(2, NULL, &output), PHASE3_NEW_EXIT_USAGE);
}

CTEST_SUITE("phase3_new_program",
            {"plan_prints_the_plan", t_plan_prints_the_plan},
            {"replay_reads_the_file_it_is_given", t_replay_reads_the_file_it_is_given},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused})
