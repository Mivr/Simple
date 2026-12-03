#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/casecmp_program.h"

enum { PATH_BYTES = 512, FILES = 5 };

static char paths[FILES][PATH_BYTES];
static char report_memory[4096];
static core_buf_t report;

static bool write_file(int index, const char *text) {
    const char *directory = getenv("TMPDIR");
    FILE *stream;
    int written = snprintf(paths[index], PATH_BYTES, "%s/side%d.txt", directory == NULL ? "/tmp" : directory, index);
    size_t len = strlen(text);
    bool complete;
    if (written < 0 || written >= PATH_BYTES) {
        return false;
    }
    stream = fopen(paths[index], "wb");
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(text, 1, len, stream) == len;
    return fclose(stream) == 0 && complete;
}

static casecmp_exit run_program(const char *case_id, const char *const texts[FILES]) {
    char *arguments[FILES + 2] = {"parity_compare", (char *)(uintptr_t)case_id, paths[0], paths[1], paths[2], paths[3],
                                  paths[4]};
    for (int index = 0; index < FILES; index++) {
        if (!write_file(index, texts[index])) {
            return CASECMP_EXIT_ERROR;
        }
    }
    if (!core_buf_init(&report, report_memory, sizeof report_memory)) {
        return CASECMP_EXIT_ERROR;
    }
    return casecmp_program(FILES + 2, arguments, &report);
}

static void t_the_program_passes_and_fails_by_its_exit(ctest_t *test) {
    static const char *const equal[FILES] = {"case c\n1 0 a\n", "case c\n1 0 a\n", "d 1\n", "d 1\n", ""};
    static const char *const differing[FILES] = {"case c\n1 0 a\n", "case c\n1 0 b\n", "d 1\n", "d 1\n", "# none\n"};
    static const char *const accepted[FILES] = {"case c\n1 0 a\n", "case c\n1 0 b\n", "d 1\n", "d 1\n",
                                                "case c step 1\nold 1 0 a\nnew 1 0 b\n"};
    CHECK_EQ_I64(test, run_program("c", equal), CASECMP_EXIT_PASS);
    CHECK_EQ_STR(test, core_buf_cstr(&report), "pass: 0 differing, 2 equal, 0 accepted\n");
    CHECK_EQ_I64(test, run_program("c", differing), CASECMP_EXIT_FAIL);
    CHECK_EQ_STR(test, core_buf_cstr(&report), "step 1: differs\nold: 1 0 a\nnew: 1 0 b\nfail: 1 differing, 1 equal, 0 accepted\n");
    CHECK_EQ_I64(test, run_program("c", accepted), CASECMP_EXIT_PASS);
}

static void t_the_program_refuses_what_it_cannot_judge(ctest_t *test) {
    static const char *const bad_accepted[FILES] = {"case c\n", "case c\n", "", "", "case c step 0\nold x\nnew y\n"};
    static const char *const fine[FILES] = {"case c\n", "case c\n", "", "", ""};
    char *too_few[2] = {"parity_compare", "c"};
    CHECK_EQ_I64(test, run_program("c", bad_accepted), CASECMP_EXIT_ERROR);
    CHECK_EQ_STR(test, core_buf_cstr(&report), "accepted line 1: the step is not 1 to 4096\n");
    CHECK_EQ_I64(test, run_program("c d", fine), CASECMP_EXIT_ERROR);
    CHECK_EQ_STR(test, core_buf_cstr(&report), "the case id is not 1 to 64 bytes of A-Z, a-z, 0-9, _, . and -: c d\n");
    CHECK(test, core_buf_init(&report, report_memory, sizeof report_memory));
    CHECK_EQ_I64(test, casecmp_program(2, too_few, &report), CASECMP_EXIT_ERROR);
    CHECK(test, strncmp(core_buf_cstr(&report), "usage: parity_compare <case id>", 31) == 0);
    CHECK_EQ_I64(test, run_program("c", fine), CASECMP_EXIT_PASS);
    CHECK(test, remove(paths[3]) == 0);
    CHECK(test, core_buf_init(&report, report_memory, sizeof report_memory));
    CHECK_EQ_I64(test, casecmp_program(FILES + 2, (char *[]){"p", "c", paths[0], paths[1], paths[2], paths[3], paths[4]},
                                       &report),
                 CASECMP_EXIT_ERROR);
    CHECK(test, strncmp(core_buf_cstr(&report), "cannot open ", 12) == 0);
}

CTEST_SUITE("casecmp_program",
            {"the_program_passes_and_fails_by_its_exit", t_the_program_passes_and_fails_by_its_exit},
            {"the_program_refuses_what_it_cannot_judge", t_the_program_refuses_what_it_cannot_judge})
