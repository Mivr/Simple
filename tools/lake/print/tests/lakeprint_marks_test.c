#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/print/lakeprint.h"

static lakeprint_marks marks_read;
static char written_text[256];
static size_t written_length;
static size_t written_limit;

static bool collect(void *context, const char *text, size_t length) {
    (void)context;
    if (length > written_limit - written_length) return false;
    memcpy(written_text + written_length, text, length);
    written_length += length;
    return true;
}

static bool reads(const char *text) {
    return lakeprint_marks_read(&marks_read, text, strlen(text));
}

static bool writes_back(const char *text) {
    written_length = 0;
    written_limit = sizeof written_text;
    if (!reads(text) || !lakeprint_marks_write(&marks_read, collect, NULL)) return false;
    return written_length == strlen(text) && memcmp(written_text, text, written_length) == 0;
}

static bool marks_are_empty(void) {
    static const lakeprint_marks empty;
    return memcmp(&marks_read, &empty, sizeof empty) == 0;
}

static void t_empty_text_is_the_first_run(ctest_t *test) {
    CHECK(test, lakeprint_marks_read(&marks_read, NULL, 0));
    CHECK(test, marks_are_empty());
    CHECK(test, writes_back(""));
    CHECK_EQ_U64(test, written_length, 0);
}

static void t_a_full_text_reads_and_writes_back(ctest_t *test) {
    const char *text = "lakemarks 1\ncommit 18446744073709551608 18446744073709551615 4294967295\n"
                       "system 1 0\nsystem 2 7\nsystem 65535 18446744073709551615\n";
    CHECK(test, writes_back(text));
    CHECK(test, marks_read.committed);
    CHECK_EQ_U64(test, marks_read.commit_offset, UINT64_MAX - 7u);
    CHECK_EQ_U64(test, marks_read.group_number, UINT64_MAX);
    CHECK_EQ_U64(test, marks_read.commit_crc, UINT32_MAX);
    CHECK(test, marks_read.marked[1] && marks_read.marked[2] && marks_read.marked[65535] && !marks_read.marked[3]);
    CHECK_EQ_U64(test, marks_read.seq[1], 0);
    CHECK_EQ_U64(test, marks_read.seq[2], 7);
    CHECK_EQ_U64(test, marks_read.seq[65535], UINT64_MAX);
    CHECK(test, writes_back("lakemarks 1\ncommit 64 1 0\n"));
}

static bool refuses_all(const char *const *texts, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        if (reads(texts[index]) || !marks_are_empty()) return false;
    }
    return true;
}

static bool accepts_all(const char *const *texts, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        if (!writes_back(texts[index])) return false;
    }
    return true;
}

static void t_the_header_line_is_exact(ctest_t *test) {
    static const char *const refused[] = {"lakemarks 2\ncommit 64 1 0\n", "lakemarks  1\ncommit 64 1 0\n",
                                          "Lakemarks 1\ncommit 64 1 0\n", "lakemarks 1", "lakemarks 1\n",
                                          "commit 64 1 0\n", "lakemarks 1\nsystem 1 1\ncommit 64 1 0\n"};
    static const char *const accepted[] = {"lakemarks 1\ncommit 64 1 0\n"};
    CHECK(test, refuses_all(refused, sizeof refused / sizeof refused[0]));
    CHECK(test, accepts_all(accepted, sizeof accepted / sizeof accepted[0]));
}

static void t_numbers_are_canonical_decimals(ctest_t *test) {
    static const char *const refused[] = {
        "lakemarks 1\ncommit 064 1 0\n", "lakemarks 1\ncommit 64 01 0\n", "lakemarks 1\ncommit 64 1 00\n",
        "lakemarks 1\ncommit +64 1 0\n", "lakemarks 1\ncommit 64  1 0\n", "lakemarks 1\ncommit 64 1\n",
        "lakemarks 1\ncommit 64 1 0 0\n", "lakemarks 1\ncommit 64 18446744073709551616 0\n",
        "lakemarks 1\ncommit 64 99999999999999999999 0\n", "lakemarks 1\ncommit 64 1 0\nsystem 1 18446744073709551616\n",
        "lakemarks 1\ncommit 64 1 0\nsystem 1 -1\n", "lakemarks 1\ncommit 64 1 0\nsystem 1 1a\n",
        "lakemarks 1\ncommit 64 1 0\nsystem 1 \n", "lakemarks 1\ncommit 64 1 0\nsystem  1 1\n"};
    static const char *const accepted[] = {"lakemarks 1\ncommit 64 18446744073709551615 0\n",
                                           "lakemarks 1\ncommit 64 1 0\nsystem 1 18446744073709551615\n",
                                           "lakemarks 1\ncommit 64 10 0\nsystem 10 100\n"};
    CHECK(test, refuses_all(refused, sizeof refused / sizeof refused[0]));
    CHECK(test, accepts_all(accepted, sizeof accepted / sizeof accepted[0]));
}

static void t_the_commit_is_aligned_past_the_header(ctest_t *test) {
    static const char *const refused[] = {"lakemarks 1\ncommit 56 1 0\n", "lakemarks 1\ncommit 0 1 0\n",
                                          "lakemarks 1\ncommit 65 1 0\n", "lakemarks 1\ncommit 68 1 0\n",
                                          "lakemarks 1\ncommit 64 0 0\n", "lakemarks 1\ncommit 64 1 4294967296\n"};
    static const char *const accepted[] = {"lakemarks 1\ncommit 72 1 0\n", "lakemarks 1\ncommit 64 2 0\n",
                                           "lakemarks 1\ncommit 64 1 4294967295\n"};
    CHECK(test, refuses_all(refused, sizeof refused / sizeof refused[0]));
    CHECK(test, accepts_all(accepted, sizeof accepted / sizeof accepted[0]));
}

static void t_systems_are_1_to_65535_in_increasing_order(ctest_t *test) {
    static const char *const refused[] = {
        "lakemarks 1\ncommit 64 1 0\nsystem 0 1\n", "lakemarks 1\ncommit 64 1 0\nsystem 65536 1\n",
        "lakemarks 1\ncommit 64 1 0\nsystem 2 1\nsystem 2 1\n", "lakemarks 1\ncommit 64 1 0\nsystem 3 1\nsystem 2 1\n",
        "lakemarks 1\ncommit 64 1 0\nsystems 2 1\n", "lakemarks 1\ncommit 64 1 0\ncommit 64 1 0\n"};
    static const char *const accepted[] = {"lakemarks 1\ncommit 64 1 0\nsystem 65535 1\n",
                                           "lakemarks 1\ncommit 64 1 0\nsystem 2 1\nsystem 3 1\n"};
    CHECK(test, refuses_all(refused, sizeof refused / sizeof refused[0]));
    CHECK(test, accepts_all(accepted, sizeof accepted / sizeof accepted[0]));
}

static void t_every_line_ends_with_a_newline(ctest_t *test) {
    static const char *const refused[] = {"lakemarks 1\ncommit 64 1 0", "lakemarks 1\ncommit 64 1 0\nsystem 1 1",
                                          "lakemarks 1\r\ncommit 64 1 0\r\n", "lakemarks 1\ncommit 64 1 0\r\n",
                                          "lakemarks 1\ncommit 64 1 0\n\n", "\n"};
    CHECK(test, refuses_all(refused, sizeof refused / sizeof refused[0]));
}

static void t_a_refused_text_leaves_empty_marks(ctest_t *test) {
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\nsystem 1 1\n"));
    CHECK(test, !reads("lakemarks 1\ncommit 64 1 0\nsystem 1 1\nsystem 0 1\n"));
    CHECK(test, marks_are_empty());
    CHECK(test, !lakeprint_marks_read(&marks_read, NULL, 1));
    CHECK(test, marks_are_empty());
    CHECK(test, !lakeprint_marks_read(NULL, "", 0));
}

static void t_a_text_over_the_limit_is_refused(ctest_t *test) {
    static char text[LAKEPRINT_MARKS_MAX_BYTES + 1];
    CHECK_EQ_U64(test, LAKEPRINT_MARKS_MAX_BYTES, 2228262);
    memset(text, 'x', sizeof text);
    memcpy(text, "lakemarks 1\ncommit 64 1 0\n", 26);
    CHECK(test, !lakeprint_marks_read(&marks_read, text, LAKEPRINT_MARKS_MAX_BYTES + 1));
    CHECK(test, !lakeprint_marks_read(&marks_read, text, LAKEPRINT_MARKS_MAX_BYTES));
    CHECK(test, lakeprint_marks_read(&marks_read, text, 26));
}

static bool refuses_to_write(const lakeprint_marks *marks, lakeprint_write_fn write) {
    written_length = 0;
    written_limit = sizeof written_text;
    return !lakeprint_marks_write(marks, write, NULL) && written_length == 0;
}

static void t_marks_without_a_commit_are_not_written(ctest_t *test) {
    CHECK(test, lakeprint_marks_read(&marks_read, NULL, 0));
    marks_read.marked[5] = true;
    CHECK(test, refuses_to_write(&marks_read, collect));
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\n"));
    marks_read.marked[0] = true;
    CHECK(test, refuses_to_write(&marks_read, collect));
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\n"));
    marks_read.commit_offset = 60;
    CHECK(test, refuses_to_write(&marks_read, collect));
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\n"));
    marks_read.group_number = 0;
    CHECK(test, refuses_to_write(&marks_read, collect));
    CHECK(test, refuses_to_write(NULL, collect));
}

static void t_a_null_sink_is_refused(ctest_t *test) {
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\n"));
    CHECK(test, refuses_to_write(&marks_read, NULL));
}

static void t_a_failing_sink_fails_the_write(ctest_t *test) {
    CHECK(test, reads("lakemarks 1\ncommit 64 1 0\nsystem 1 1\n"));
    written_length = 0;
    written_limit = 10;
    CHECK(test, !lakeprint_marks_write(&marks_read, collect, NULL));
    written_limit = 37;
    CHECK(test, lakeprint_marks_write(&marks_read, collect, NULL));
}

CTEST_SUITE("lakeprint_marks", {"empty_text_is_the_first_run", t_empty_text_is_the_first_run},
            {"a_full_text_reads_and_writes_back", t_a_full_text_reads_and_writes_back},
            {"the_header_line_is_exact", t_the_header_line_is_exact},
            {"numbers_are_canonical_decimals", t_numbers_are_canonical_decimals},
            {"the_commit_is_aligned_past_the_header", t_the_commit_is_aligned_past_the_header},
            {"systems_are_1_to_65535_in_increasing_order", t_systems_are_1_to_65535_in_increasing_order},
            {"every_line_ends_with_a_newline", t_every_line_ends_with_a_newline},
            {"a_refused_text_leaves_empty_marks", t_a_refused_text_leaves_empty_marks},
            {"a_text_over_the_limit_is_refused", t_a_text_over_the_limit_is_refused},
            {"marks_without_a_commit_are_not_written", t_marks_without_a_commit_are_not_written},
            {"a_null_sink_is_refused", t_a_null_sink_is_refused},
            {"a_failing_sink_fails_the_write", t_a_failing_sink_fails_the_write})
