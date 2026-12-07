#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

static bool contains(core_str_t text, const char *needle, size_t length) {
    if (length > text.len) return false;
    for (size_t place = 0; place + length <= text.len; place++) {
        if (memcmp(text.ptr + place, needle, length) == 0) return true;
    }
    return false;
}

static bool seeded(void) {
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_FEATURE, .when = VB_NOW - VB_HOUR, .title = "aXz",
                              .body = "aXz"};
    view_bench_move move = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_DECLINED, .when = VB_NOW - VB_HOUR,
                            .note = "aXz"};
    return view_bench_standard() && feedback_view_bench_person(VB_MIRA, "aXz") && feedback_view_bench_request(&request) == 1 &&
           view_bench_move_to(&move) && view_bench_comment(VB_TEO, 1, VB_NOW - VB_HOUR, "aXz");
}

static void put_byte(unsigned value) {
    requests_book *book = view_bench_book_mut();
    book->request[0].title[1] = (char)value;
    book->body_pool[book->request[0].body_at + 1u] = (char)value;
    book->comment_pool[book->comment[0].text_at + 1u] = (char)value;
    book->change[0].note[1] = (char)value;
    if (value != 0) view_bench_name_byte(VB_MIRA, value);
}

static bool shown_text(const feedback_answered *answered, core_str_t *text) {
    static view_bench_direct_run run;
    bool is_error = true;
    run.reads = 2;
    return view_bench_direct_is(answered, "", 0, &run) && view_bench_direct_text(&run, text, &is_error) && !is_error;
}

static size_t piece(char *out, const char *before, unsigned value, bool indented) {
    size_t length = strlen(before);
    memcpy(out, before, length);
    out[length++] = 'a';
    out[length++] = (char)value;
    if (indented && value == '\n') {
        out[length++] = ' ';
        out[length++] = ' ';
    }
    out[length++] = 'z';
    return length;
}

static bool holds(core_str_t text, const char *before, unsigned value, bool indented) {
    char out[64];
    return contains(text, out, piece(out, before, value, indented));
}

static bool line_holds(unsigned value) {
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    core_str_t text;
    if (!shown_text(&list, &text) || !holds(text, ": ", value, false)) return false;
    return value == 0 || holds(text, " | by ", value, false);
}

static bool get_holds(unsigned value) {
    feedback_answered get = view_bench_get(1, 0);
    core_str_t text;
    if (!shown_text(&get, &text)) return false;
    return holds(text, "R-1 feature: ", value, false) && holds(text, "Body:\n  ", value, true) &&
           holds(text, "; note: ", value, false) && holds(text, ": ", value, true);
}

static void t_user_texts_are_written_as_reqtool_wrote_them(ctest_t *test) {
    CHECK(test, seeded());
    for (unsigned value = 0; value <= UINT8_MAX; value++) {
        put_byte(value);
        CHECK(test, line_holds(value));
        CHECK(test, get_holds(value));
    }
}

static void t_a_body_and_a_comment_break_lines_with_two_spaces(ctest_t *test) {
    feedback_answered get = view_bench_get(1, 0);
    view_bench_new request = {.author = VB_MIRA, .kind = FEEDBACK_KIND_BUG, .when = VB_NOW, .title = "t", .body = "one\n\ntwo\n"};
    CHECK(test, view_bench_standard());
    CHECK_EQ_U64(test, feedback_view_bench_request(&request), 1);
    CHECK(test, view_bench_comment(VB_DARA, 1, VB_NOW, "\n\tx\n"));
    CHECK(test, view_bench_show(&get));
    CHECK(test, feedback_view_bench_has("Body:\n  one\n  \n  two\n  \n"));
    CHECK(test, feedback_view_bench_has("\xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0: \n  \tx\n  \n"));
}

static void t_an_argument_error_is_shown_as_given_with_one_line_end(ctest_t *test) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_EDIT_REQUEST, FEEDBACK_OUTCOME_BAD_ARGUMENTS, 0);
    view_bench_reply reply = {.is_error = true, .text = "give title, body or both\n"};
    CHECK(test, view_bench_standard());
    CHECK(test, feedback_view_bench_reply_is(&answered, "give title, body or both", &reply));
    CHECK(test, feedback_view_bench_reply_is(&answered, "give title, body or both\n", &reply));
    reply.text = "\n";
    CHECK(test, feedback_view_bench_reply_is(&answered, "", &reply));
    reply.text = "a\xFF\x01\n";
    CHECK(test, feedback_view_bench_reply_is(&answered, "a\xFF\x01", &reply));
}

CTEST_SUITE("feedback_view_text",
            {"user_texts_are_written_as_reqtool_wrote_them", t_user_texts_are_written_as_reqtool_wrote_them},
            {"a_body_and_a_comment_break_lines_with_two_spaces", t_a_body_and_a_comment_break_lines_with_two_spaces},
            {"an_argument_error_is_shown_as_given_with_one_line_end", t_an_argument_error_is_shown_as_given_with_one_line_end})
