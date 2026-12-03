#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/tests/casekit.h"

static const char every_byte_line[] = "7 1 \\x00\\x01\\t\\n\\x0b\\x0c\\r\\x1f !\"\\\\~\\x7f\x80\xff\n";

static void put_every_kind_of_byte(core_buf_t *out, uint32_t step_number) {
    static const char bytes[] = "\0\x01\t\n\x0b\x0c\r\x1f !\"\\~\x7f\x80\xff";
    case_put_line(out, step_number, true, (core_str_t){bytes, sizeof bytes - 1u});
}

static void t_transcript_lines_are_stable(ctest_t *test) {
    core_buf_t *out = casekit_out();
    case_put_head(out, core_str_from_cstr("people-basic"));
    case_put_line(out, 1, false, core_str_from_cstr("Active people: 2.\nperson 1: Ann; email a@example.com; active\n"));
    case_put_line(out, 2, true, core_str_from_cstr("Refused: no signed-in caller."));
    case_put_line(out, 3, false, core_str_from_cstr(""));
    CHECK_EQ_STR(test, casekit_out_text(), "case people-basic\n"
                                           "1 0 Active people: 2.\\nperson 1: Ann; email a@example.com; active\\n\n"
                                           "2 1 Refused: no signed-in caller.\n"
                                           "3 0 \n");
    out = casekit_out();
    put_every_kind_of_byte(out, 7);
    CHECK_EQ_STR(test, casekit_out_text(), every_byte_line);
}

static void t_the_same_reply_gives_the_same_bytes(ctest_t *test) {
    char first[256];
    core_buf_t *out = casekit_out();
    put_every_kind_of_byte(out, 4294967295u);
    CHECK(test, strlen(casekit_out_text()) < sizeof first);
    memcpy(first, casekit_out_text(), strlen(casekit_out_text()) + 1u);
    out = casekit_out();
    put_every_kind_of_byte(out, 4294967295u);
    CHECK_EQ_STR(test, casekit_out_text(), first);
    CHECK(test, strncmp(first, "4294967295 1 ", 13) == 0);
}

static void t_an_escaped_line_holds_no_control_byte(ctest_t *test) {
    char bytes[256];
    core_buf_t *out = casekit_out();
    const char *text;
    for (size_t index = 0; index < sizeof bytes; index++) {
        bytes[index] = (char)index;
    }
    case_put_escaped(out, (core_str_t){bytes, sizeof bytes});
    text = casekit_out_text();
    for (size_t index = 0; text[index] != '\0'; index++) {
        CHECK(test, (unsigned char)text[index] >= 0x20u && (unsigned char)text[index] != 0x7Fu);
    }
    CHECK_EQ_U64(test, strlen(text), 32u * 4u - 3u * 2u + 95u + 1u + 4u + 128u);
}

static void t_a_line_that_does_not_fit_marks_the_overflow(ctest_t *test) {
    core_buf_t small;
    char memory[8];
    CHECK(test, core_buf_init(&small, memory, sizeof memory));
    case_put_line(&small, 12, false, core_str_from_cstr("abcdef"));
    CHECK(test, core_buf_overflow(&small));
    CHECK(test, core_buf_init(&small, memory, sizeof memory));
    case_put_escaped(&small, (core_str_t){NULL, 3});
    case_put_escaped(NULL, core_str_from_cstr("x"));
    CHECK_EQ_U64(test, core_buf_len(&small), 0);
    CHECK(test, !core_buf_overflow(&small));
}

CTEST_SUITE("case_transcript",
            {"transcript_lines_are_stable", t_transcript_lines_are_stable},
            {"the_same_reply_gives_the_same_bytes", t_the_same_reply_gives_the_same_bytes},
            {"an_escaped_line_holds_no_control_byte", t_an_escaped_line_holds_no_control_byte},
            {"a_line_that_does_not_fit_marks_the_overflow", t_a_line_that_does_not_fit_marks_the_overflow})
