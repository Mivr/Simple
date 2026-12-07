#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static bool bad_is(uint16_t tool, const char *text) {
    sync_answered answered = view_bench_answered(tool, SYNC_OUTCOME_BAD_ARGUMENTS, 0);
    view_bench_reply reply = {.is_error = true, .text = text};
    return sync_view_bench_reply_is(&answered, text, &reply);
}

static void t_any_argument_is_refused_by_name(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_STATUS, "Bad argument system: get_sync_status takes no arguments."));
}

static void t_a_long_argument_name_is_carried_as_cut(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_STATUS,
                       "Bad argument aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: get_sync_status takes no "
                       "arguments."));
}

static void t_another_key_is_refused_by_name(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_NOW, "Bad argument systems: sync_now takes only system."));
    CHECK(test, bad_is(SYNC_TOOL_NOW, "Bad argument force: sync_now takes only system."));
}

static void t_system_must_be_a_string(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_NOW, "Bad argument system: it must be a string."));
}

static void t_unknown_system_lists_the_names(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_NOW,
                       "Bad argument system: no outside system is named \"bar\"; the names are pos, access, website, viva."));
    CHECK(test, bad_is(SYNC_TOOL_NOW,
                       "Bad argument system: no outside system is named \"\"; the names are pos, access, website, viva."));
}

static void t_a_bad_argument_is_an_error_whatever_the_state(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_BAD_ARGUMENTS, SYNC_SYSTEMS_ALL);
    view_bench_reply reply = {.is_error = true, .text = "x"};
    CHECK(test, sync_view_bench_open());
    view_bench_status()->adapters[OUTSIDE_STATUS_ICASH].last_ok_s = 1796500800;
    CHECK_EQ_I64(test, view_bench_publish_status(), EVTEST_OK);
    CHECK(test, sync_view_bench_reply_is(&answered, "x", &reply));
}

static void t_an_empty_text_is_an_empty_error(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, bad_is(SYNC_TOOL_STATUS, ""));
}

CTEST_SUITE("sync_view_args",
            {"any_argument_is_refused_by_name", t_any_argument_is_refused_by_name},
            {"a_long_argument_name_is_carried_as_cut", t_a_long_argument_name_is_carried_as_cut},
            {"another_key_is_refused_by_name", t_another_key_is_refused_by_name},
            {"system_must_be_a_string", t_system_must_be_a_string},
            {"unknown_system_lists_the_names", t_unknown_system_lists_the_names},
            {"a_bad_argument_is_an_error_whatever_the_state", t_a_bad_argument_is_an_error_whatever_the_state},
            {"an_empty_text_is_an_empty_error", t_an_empty_text_is_an_empty_error})
