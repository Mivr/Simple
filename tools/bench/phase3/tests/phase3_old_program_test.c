#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_old_program.h"
#include "tools/bench/phase3/small_dlog.h"

enum { PATH_BYTES = 512 };

static char path_room[PATH_BYTES];
static char output_room[PHASE3_OLD_OUTPUT_BYTES];
static core_buf_t output;

static const char *saved_log(void) {
    const char *directory = getenv("TMPDIR");
    FILE *stream;
    bool complete;
    int written = snprintf(path_room, sizeof path_room, "%s/phase3_small.dlog", directory == NULL ? "." : directory);
    if (written < 0 || written >= PATH_BYTES) {
        return "";
    }
    stream = fopen(path_room, "wb");
    if (stream == NULL) {
        return "";
    }
    complete = fwrite(phase3_small_dlog, 1, phase3_small_dlog_len, stream) == phase3_small_dlog_len;
    return fclose(stream) == 0 && complete ? path_room : "";
}

static phase3_old_exit run_program(int count, const char *const *words) {
    char *arguments[5] = {NULL, NULL, NULL, NULL, NULL};
    for (int index = 0; index < count && index < 5; index++) {
        arguments[index] = (char *)(uintptr_t)words[index];
    }
    if (!core_buf_init(&output, output_room, sizeof output_room)) {
        return PHASE3_OLD_EXIT_USAGE;
    }
    return phase3_old_program(count, arguments, &output);
}

static void t_replay_reads_the_log_it_is_given(ctest_t *test) {
    const char *words[] = {"phase3_old", "replay", saved_log(), "2"};
    CHECK_EQ_I64(test, run_program(4, words), PHASE3_OLD_EXIT_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&output), "replay old rounds 2 bytes 864 records 8 torn 0 result 3\n");
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    static const char *const no_command[] = {"phase3_old"};
    static const char *const bad_rounds[] = {"phase3_old", "replay", "x", "-1"};
    static const char *const missing[] = {"phase3_old", "replay", "/nonexistent/club.dlog", "1"};
    CHECK_EQ_I64(test, run_program(1, no_command), PHASE3_OLD_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, bad_rounds), PHASE3_OLD_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, missing), PHASE3_OLD_EXIT_USAGE);
    CHECK_EQ_I64(test, phase3_old_program(4, NULL, &output), PHASE3_OLD_EXIT_USAGE);
}

CTEST_SUITE("phase3_old_program",
            {"replay_reads_the_log_it_is_given", t_replay_reads_the_log_it_is_given},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused})
