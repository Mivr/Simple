#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { BYTES = 256 };

static bool world(void) {
    return vr_scene(vr_local("2026-12-02", 10, 0)) && vr_publish();
}

static void masked_expected(char *expected, uint8_t value) {
    char shown = (char)value;
    if (value < 0x20 || value == 0x7F) shown = '?';
    memcpy(expected, "ab", 2);
    expected[2] = shown;
    memcpy(expected + 3, "cd\n", 3);
}

static void t_user_texts_are_written_as_labourtool_wrote_them(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    unsigned char tail[5] = {'a', 'b', 0, 'c', 'd'};
    char expected[8];
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    answered.outcome = STAFF_OUTCOME_BAD_ARGUMENTS;
    for (unsigned value = 0; value < BYTES; value++) {
        tail[2] = (unsigned char)value;
        masked_expected(expected, (uint8_t)value);
        CHECK(test, vr_deliver_bytes(&answered, tail, sizeof tail) == EVTEST_OK);
        CHECK(test, vr_rendered(&text, &is_error) && is_error);
        CHECK(test, text.len == 6 && memcmp(text.ptr, expected, 6) == 0);
    }
}

static bool error_says(staff_answered_report *answered, const char *tail, const char *expected) {
    core_str_t text;
    bool is_error = false;
    answered->outcome = STAFF_OUTCOME_BAD_ARGUMENTS;
    return vr_deliver(answered, tail) == EVTEST_OK && vr_rendered(&text, &is_error) && is_error &&
           text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static void t_an_error_text_is_one_line_and_an_error(ctest_t *test) {
    staff_answered_report coverage = vr_coverage_default();
    staff_answered_report report = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    CHECK(test, error_says(&coverage, "to_date: required with from_date.", "to_date: required with from_date.\n"));
    CHECK(test, error_says(&report, "month: give a month as YYYY-MM.", "month: give a month as YYYY-MM.\n"));
    CHECK(test, error_says(&report, "unknown argument: caf\xC3\xA9.", "unknown argument: caf\xC3\xA9.\n"));
}

static void t_the_module_handles_only_its_answer_and_emits_one_reply(ctest_t *test) {
    CHECK_EQ_STR(test, view_report_module.name, "staff.view_report");
    CHECK_EQ_U64(test, view_report_module.handler_count, 1);
    CHECK_EQ_U64(test, view_report_module.handlers[0].kind, STAFF_ANSWERED_REPORT);
    CHECK_EQ_U64(test, view_report_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, view_report_module.handlers[0].emits[0].kind, STAFF_CALL_REPLY);
    CHECK_EQ_U64(test, view_report_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, view_report_module.state_bytes, 0);
    CHECK_EQ_U64(test, view_report_module.read_count, 5);
}

static void t_a_reply_copies_the_connection_and_goes_out_once(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    CHECK(test, vr_deliver(&answered, "") == EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(vr_get()), 1);
    CHECK(test, vr_rendered(&text, &is_error) && !is_error);
}

static void t_the_report_is_the_same_whichever_way_it_is_delivered(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    static char kept[ROWS_TEXT_MAX];
    core_str_t direct;
    bool is_error = false;
    CHECK(test, world());
    CHECK(test, vr_direct_text(vr_direct(&answered, "", 0), &direct, &is_error));
    memcpy(kept, direct.ptr, direct.len + 1u);
    CHECK_EQ_STR(test, vr_text(&answered), kept);
}

CTEST_SUITE("view_report_text",
            {"user_texts_are_written_as_labourtool_wrote_them", t_user_texts_are_written_as_labourtool_wrote_them},
            {"an_error_text_is_one_line_and_an_error", t_an_error_text_is_one_line_and_an_error},
            {"the_module_handles_only_its_answer_and_emits_one_reply", t_the_module_handles_only_its_answer_and_emits_one_reply},
            {"a_reply_copies_the_connection_and_goes_out_once", t_a_reply_copies_the_connection_and_goes_out_once},
            {"the_report_is_the_same_whichever_way_it_is_delivered", t_the_report_is_the_same_whichever_way_it_is_delivered})
