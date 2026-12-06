#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

static const char refused[] = "Refused: 2026-11 is not closed; close it first.\n";

static void t_only_the_export_tool_is_answered(ctest_t *test) {
    static const uint16_t others[] = {0, 10, 12, 16, 17, 19, 20, 21, CALL_TOOL_MAX};
    books_answered answered;
    CHECK(test, export_open());
    for (size_t place = 0; place < sizeof others / sizeof others[0]; place++) {
        answered = export_read("2026-11-01", BOOKS_PART_MANIFEST, 0);
        answered.call.ticket.tool = others[place];
        CHECK(test, export_deliver(&answered, "", 0) == EVTEST_OK);
        CHECK_EQ_U64(test, export_outputs(), 0);
    }
    answered = export_refused("2026-11-01");
    CHECK(test, export_error_is(&answered, "", refused));
    CHECK_EQ_U64(test, export_outputs(), 1);
}

static void t_text_outcomes_print_the_tail_or_the_broken_text(ctest_t *test) {
    books_answered bad = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_BAD_ARGUMENTS);
    books_answered broken = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_BROKEN);
    CHECK(test, export_open());
    CHECK(test, export_error_is(&bad, "part: give manifest, files, bank_lines, fiscal, purchases or cash.",
                                "part: give manifest, files, bank_lines, fiscal, purchases or cash.\n"));
    CHECK(test, export_error_is(&bad, "give a month as YYYY-MM.", "give a month as YYYY-MM.\n"));
    CHECK(test, export_broken_reply(&bad, ""));
    CHECK(test, export_error_is(&broken, "the month-end tools are not available.",
                                "the month-end tools are not available.\n"));
    CHECK(test, export_broken_reply(&broken, ""));
}

static void t_an_open_month_is_refused_in_the_old_words(ctest_t *test) {
    books_answered answered = export_refused("2026-11-01");
    CHECK(test, export_open());
    CHECK(test, export_error_is(&answered, "", refused));
    answered = export_refused("2099-12-01");
    CHECK(test, export_error_is(&answered, "", "Refused: 2099-12 is not closed; close it first.\n"));
}

static bool direct_broken(const books_answered *answered, uint8_t without, bool without_scratch) {
    static export_capture capture;
    export_direct given = {.without = without, .without_scratch = without_scratch};
    core_str_t text;
    bool is_error = false;
    export_direct_run(answered, &given, &capture);
    if (capture.commits != 1u) return false;
    if (!export_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error)) return false;
    return is_error && strcmp(text.ptr, export_not_available) == 0;
}

static void t_an_answer_that_cannot_be_read_is_broken(ctest_t *test) {
    books_answered answered = export_read("2026-11-01", BOOKS_PART_FILES, 0);
    CHECK(test, world_november());
    CHECK(test, export_broken_reply(&answered, "tail"));
    answered.part = 0;
    CHECK(test, export_broken_reply(&answered, ""));
    answered.part = BOOKS_PART_CASH + 1u;
    CHECK(test, direct_broken(&answered, 0, false));
    answered = export_read("2026-11-02", BOOKS_PART_FILES, 0);
    CHECK(test, export_broken_reply(&answered, ""));
    answered = export_read("2026-10-01", BOOKS_PART_FILES, 0);
    CHECK(test, export_broken_reply(&answered, ""));
    answered = export_read("1999-12-01", BOOKS_PART_FILES, 0);
    CHECK(test, export_broken_reply(&answered, ""));
    answered = export_refused("2026-11-01");
    answered.reason = BOOKS_MONTHEND_REJECT_CLOSED;
    CHECK(test, export_broken_reply(&answered, ""));
    answered = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_DONE);
    answered.month_day = export_day("2026-11-01");
    answered.part = BOOKS_PART_FILES;
    CHECK(test, export_broken_reply(&answered, ""));
}

static void t_a_text_size_that_disagrees_is_broken(ctest_t *test) {
    books_answered answered = export_read("2026-11-01", BOOKS_PART_FILES, 0);
    static export_capture capture;
    export_direct given = {.tail = (const unsigned char *)"abc", .tail_bytes = 3};
    core_str_t text;
    bool is_error = false;
    CHECK(test, world_november());
    answered.text_bytes = 3;
    CHECK(test, direct_broken(&answered, 0, false));
    answered = export_answered(VIEW_EXPORT_TOOL, BOOKS_OUTCOME_BAD_ARGUMENTS);
    answered.text_bytes = 2;
    export_direct_run(&answered, &given, &capture);
    CHECK(test, export_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && strcmp(text.ptr, export_not_available) == 0);
    answered.text_bytes = 3;
    export_direct_run(&answered, &given, &capture);
    CHECK(test, export_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && strcmp(text.ptr, "abc\n") == 0);
}

static void t_every_read_and_the_scratch_are_required(ctest_t *test) {
    books_answered answered = export_read("2026-11-01", BOOKS_PART_FILES, 0);
    static export_capture capture;
    export_direct given = {0};
    CHECK(test, world_november());
    for (uint8_t without = 1; without <= 8u; without++) CHECK(test, direct_broken(&answered, without, false));
    CHECK(test, direct_broken(&answered, 0, true));
    export_direct_run(&answered, &given, &capture);
    CHECK_EQ_U64(test, capture.commits, 1);
    CHECK(test, !direct_broken(&answered, 0, false));
}

CTEST_SUITE("view_export_basic", {"only_the_export_tool_is_answered", t_only_the_export_tool_is_answered},
            {"text_outcomes_print_the_tail_or_the_broken_text", t_text_outcomes_print_the_tail_or_the_broken_text},
            {"an_open_month_is_refused_in_the_old_words", t_an_open_month_is_refused_in_the_old_words},
            {"an_answer_that_cannot_be_read_is_broken", t_an_answer_that_cannot_be_read_is_broken},
            {"a_text_size_that_disagrees_is_broken", t_a_text_size_that_disagrees_is_broken},
            {"every_read_and_the_scratch_are_required", t_every_read_and_the_scratch_are_required})
