#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/tests/casekit.h"

typedef struct refusal_row {
    const char *text;
    const char *why;
} refusal_row;

static void check_rows(ctest_t *test, const refusal_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, casekit_read(rows[index].text), CASE_E_INVALID);
        CHECK_EQ_STR(test, casekit_why(), rows[index].why);
        CHECK_EQ_U64(test, casekit_file()->step_count, 0);
        CHECK_EQ_U64(test, casekit_file()->text_len, 0);
    }
}

static void t_a_bad_line_is_refused_with_its_number(ctest_t *test) {
    static const refusal_row rows[] = {
        {"case c\nat 1\ncrash\n\n# x\nfly\n", "line 6: the line does not start with case, at, call, ticks, answer, crash, "
                                             "capture, tools/list or initialize"},
        {"# x\nat 1\n", "line 2: the first line of a case is case <id>"},
        {"case c\ncase d\n", "line 2: the case line is given twice"},
        {"case c\ncrash\n", "line 2: a step comes before the first at line"},
        {"case c\nat 1\ncrash\ncrash x\n", "line 4: the line has more words than its keyword takes"},
        {"case c\nat 1\ncrash \n", "line 3: words are separated by exactly one space and a line ends with no space"},
        {"case c\nat 1\nticks  3\n", "line 3: words are separated by exactly one space and a line ends with no space"},
        {"case c\nat 1\ncrash\r\n", "line 3: the line holds a carriage return; lines end with LF alone"},
        {"case c\nat 1\n\n\n\n\n\n\n\n\n\n\nat x\n", "line 13: the time is not a number of seconds from 0 to 253402300799"},
    };
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
    CHECK_EQ_I64(test, casekit_read_bytes("case c\nat 1\ncr\0sh\n", 18), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "line 3: the line holds a NUL byte");
}

static void t_a_bad_case_or_clock_line_is_refused(ctest_t *test) {
    static const refusal_row rows[] = {
        {"case\n", "line 1: case needs the id of the case"},
        {"case a b\n", "line 1: the line has more words than its keyword takes"},
        {"case a/b\n", "line 1: the case id is not 1 to 64 bytes of A-Z, a-z, 0-9, _, . and -"},
        {"case \"a\"\n", "line 1: a word without quotes holds a quote, a backslash or a control byte"},
        {"case c\nat\n", "line 2: at needs a time in seconds"},
        {"case c\nat +1\n", "line 2: at +<seconds> comes before the first at <seconds>"},
        {"case c\nat -1\n", "line 2: the time is not a number of seconds from 0 to 253402300799"},
        {"case c\nat 253402300800\n", "line 2: the time is not a number of seconds from 0 to 253402300799"},
        {"case c\nat 253402300790\nat +10\n", "line 3: the time is not a number of seconds from 0 to 253402300799"},
        {"case c\nat 253402300799\nticks 1\n", "line 3: the ticks move the clock past 253402300799"},
        {"case c\nat 1\nticks 0\n", "line 3: the count of ticks is not 1 to 86400"},
        {"case c\nat 1\nticks 86401\n", "line 3: the count of ticks is not 1 to 86400"},
        {"case c\nat 1\nticks\n", "line 3: ticks needs a count"},
        {"case c\n", "the case has no step"},
        {"# only\n\n", "the case has no case line"},
        {"", "the case has no case line"},
    };
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_bad_call_line_is_refused(ctest_t *test) {
    static const refusal_row rows[] = {
        {"case c\nat 1\ncall\n", "line 3: call needs a credential, a form and arguments"},
        {"case c\nat 1\ncall -\n", "line 3: call needs a form and arguments"},
        {"case c\nat 1\ncall - x\n", "line 3: call needs arguments"},
        {"case c\nat 1\ncall none x {}\n", "line 3: the credential is not -, token:<name> or raw:<text>"},
        {"case c\nat 1\ncall -x x {}\n", "line 3: the credential is not -, token:<name> or raw:<text>"},
        {"case c\nat 1\ncall token: x {}\n", "line 3: token: needs the name of a fixture token"},
        {"case c\nat 1\ncall token:\"\" x {}\n", "line 3: the token name is empty"},
        {"case c\nat 1\ncall raw: x {}\n", "line 3: raw: needs the text of the header"},
        {"case c\nat 1\ncall raw:\"a x {}\n", "line 3: a quoted text has no closing quote"},
        {"case c\nat 1\ncall raw:\"\\q\" x {}\n", "line 3: a quoted text holds an escape other than \\\\, \\\", \\n, \\r, "
                                                 "\\t and \\xHH"},
        {"case c\nat 1\ncall raw:\"\\x4\" x {}\n", "line 3: a quoted text holds an escape other than \\\\, \\\", \\n, "
                                                  "\\r, \\t and \\xHH"},
        {"case c\nat 1\ncall raw:\"\t\" x {}\n", "line 3: a quoted text holds a control byte; write it as \\xHH"},
        {"case c\nat 1\ncall raw:\"a\"b x {}\n", "line 3: words are separated by exactly one space and a line ends with "
                                                "no space"},
        {"case c\nat 1\ncall - People.list {}\n", "line 3: the family and the action are not each 1 to 64 bytes of a-z, "
                                                 "0-9 and _ starting with a letter"},
        {"case c\nat 1\ncall - a.b.c {}\n", "line 3: the family and the action are not each 1 to 64 bytes of a-z, 0-9 "
                                           "and _ starting with a letter"},
        {"case c\nat 1\ncall - 1tool {}\n", "line 3: the old tool name is not 1 to 64 bytes of a-z, 0-9 and _ starting "
                                           "with a letter"},
        {"case c\nat 1\ncall - x  {}\n", "line 3: words are separated by exactly one space and a line ends with no space"},
        {"case c\nat 1\ncall - x {\"a\":$A}\n", "line 3: $A is not captured by an earlier step"},
    };
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_bad_answer_or_capture_line_is_refused(ctest_t *test) {
    static const refusal_row rows[] = {
        {"case c\nat 1\nanswer\n", "line 3: answer needs a service, an operation, a status and a body"},
        {"case c\nat 1\nanswer s\n", "line 3: answer needs an operation"},
        {"case c\nat 1\nanswer s o\n", "line 3: answer needs a status"},
        {"case c\nat 1\nanswer s o 200\n", "line 3: answer needs a body file or -"},
        {"case c\nat 1\nanswer S o 200 -\n", "line 3: the service and the operation are not each 1 to 64 bytes of a-z, "
                                            "0-9, _, . and - starting with a letter or a digit"},
        {"case c\nat 1\nanswer s o 99 -\n", "line 3: the status is not 100 to 599"},
        {"case c\nat 1\nanswer s o 600 -\n", "line 3: the status is not 100 to 599"},
        {"case c\nat 1\nanswer s o 200 ../x\n", "line 3: the body file is not - or a relative path of at most 255 bytes of "
                                               "A-Z, a-z, 0-9, _, ., - and / with no empty, . or .. part"},
        {"case c\nat 1\nanswer s o 200 /x\n", "line 3: the body file is not - or a relative path of at most 255 bytes of "
                                             "A-Z, a-z, 0-9, _, ., - and / with no empty, . or .. part"},
        {"case c\nat 1\ncapture A x y\n", "line 3: a capture comes before any reply"},
        {"case c\nat 1\ncrash\ninitialize\ncapture a x y\n", "line 5: the capture name is not 1 to 32 bytes of A-Z, 0-9 and "
                                                            "_ starting with a letter"},
        {"case c\nat 1\ninitialize\ncapture A x\n", "line 4: capture needs the text after the value"},
        {"case c\nat 1\ninitialize\ncapture A x \"\"\n", "line 4: the text after the value is empty"},
        {"case c\nat 1\ninitialize x\n", "line 3: the credential is not -, token:<name> or raw:<text>"},
        {"case c\nat 1\ntools/list - x\n", "line 3: the line has more words than its keyword takes"},
    };
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_limits_are_refused_with_the_line(ctest_t *test) {
    char *room = casekit_room();
    uint32_t used = 14;
    memcpy(room, "case big\nat 1\n", used);
    for (uint32_t index = 0; index <= CASE_STEPS; index++) {
        memcpy(room + used, "crash\n", 6);
        used += 6u;
    }
    CHECK_EQ_I64(test, casekit_read_bytes(room, used), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "line 4099: the case has more than 4096 steps");
    memset(room, '#', CASE_BYTES + 1u);
    CHECK_EQ_I64(test, casekit_read_bytes(room, CASE_BYTES + 1u), CASE_E_TOO_LARGE);
    CHECK_EQ_STR(test, casekit_why(), "the case is larger than 1048576 bytes");
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ninitialize\ncapture A12345678901234567890123456789012 x y\n"),
                 CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "line 4: the capture name is not 1 to 32 bytes of A-Z, 0-9 and _ starting with a "
                                      "letter");
    CHECK_EQ_I64(test, casekit_read("case c\nat 1\ncall - x $A12345678901234567890123456789012\n"), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "line 3: a $ name is longer than 32 bytes");
}

static void t_more_than_64_capture_names_are_refused(ctest_t *test) {
    char *room = casekit_room();
    uint32_t used = 23;
    memcpy(room, "case c\nat 1\ninitialize\n", used);
    for (uint32_t index = 0; index <= CASE_CAPTURES; index++) {
        char line[] = "capture AAA x y\n";
        line[9] = (char)('A' + index / 26u);
        line[10] = (char)('A' + index % 26u);
        memcpy(room + used, line, sizeof line - 1u);
        used += (uint32_t)(sizeof line - 1u);
    }
    CHECK_EQ_I64(test, casekit_read_bytes(room, used), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_why(), "line 68: the case captures more than 64 names");
    CHECK_EQ_I64(test, casekit_read_bytes(room, used - 16u), CASE_OK);
    CHECK_EQ_U64(test, casekit_file()->capture_count, 64);
}

static void t_a_null_argument_is_refused_untouched(ctest_t *test) {
    core_buf_t *why = casekit_out();
    CHECK_EQ_I64(test, case_read(NULL, core_str_from_cstr("case c\nat 1\ncrash\n"), why), CASE_E_ARG);
    CHECK_EQ_I64(test, case_read(casekit_file(), core_str_from_cstr("case c\nat 1\ncrash\n"), NULL), CASE_E_ARG);
    CHECK_EQ_I64(test, case_read(casekit_file(), (core_str_t){NULL, 3}, why), CASE_E_ARG);
    CHECK_EQ_U64(test, core_buf_len(why), 0);
    CHECK_EQ_I64(test, case_read(casekit_file(), (core_str_t){NULL, 0}, why), CASE_E_INVALID);
    CHECK_EQ_STR(test, casekit_out_text(), "the case has no case line");
}

CTEST_SUITE("case_refusal",
            {"a_bad_line_is_refused_with_its_number", t_a_bad_line_is_refused_with_its_number},
            {"a_bad_case_or_clock_line_is_refused", t_a_bad_case_or_clock_line_is_refused},
            {"a_bad_call_line_is_refused", t_a_bad_call_line_is_refused},
            {"a_bad_answer_or_capture_line_is_refused", t_a_bad_answer_or_capture_line_is_refused},
            {"limits_are_refused_with_the_line", t_limits_are_refused_with_the_line},
            {"more_than_64_capture_names_are_refused", t_more_than_64_capture_names_are_refused},
            {"a_null_argument_is_refused_untouched", t_a_null_argument_is_refused_untouched})
