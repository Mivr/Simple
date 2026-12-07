#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static const int64_t december_five_20_00_utc = 1796500800;
static const int64_t december_five_19_58_10_utc = 1796500690;
static const int64_t july_four_18_30_utc = 1783189800;

static const char *const idle_never =
    ": last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n";

static char expected[2048];
static char line[256];
static char text[1024];

static void begin_expected(void) {
    strcpy(expected, "4 outside systems.\n");
}

static void add_idle(const char *name) {
    strcat(expected, name);
    strcat(expected, idle_never);
}

static outside_status_adapter *adapter(unsigned index) {
    return &view_bench_status()->adapters[index];
}

static bool status_is(const char *wanted) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    view_bench_reply reply = {.is_error = false, .text = wanted};
    if (view_bench_publish_status() != EVTEST_OK) return false;
    return sync_view_bench_reply_is(&answered, "", &reply);
}

static void t_never_synced_says_never_and_none(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    begin_expected();
    add_idle("pos");
    add_idle("access");
    add_idle("website");
    add_idle("viva");
    CHECK(test, status_is(expected));
}

static void t_contract_example_in_local_time(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_ICASH)->last_ok_s = december_five_20_00_utc;
    adapter(OUTSIDE_STATUS_ACCESS)->last_failure_s = december_five_19_58_10_utc;
    adapter(OUTSIDE_STATUS_ACCESS)->last_outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    adapter(OUTSIDE_STATUS_ACCESS)->call = 7;
    CHECK(test, status_is("4 outside systems.\n"
                          "pos: last successful pull 2026-12-05 22:00; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "access: last successful pull never; last failure 2026-12-05 21:58: the credentials were refused; "
                          "waiting changes 0; failed changes 0; a call is running now.\n"
                          "website: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"));
}

static void t_summer_time_is_three_hours_ahead(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_VIVA)->last_ok_s = july_four_18_30_utc;
    CHECK(test, status_is("4 outside systems.\n"
                          "pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "website: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "viva: last successful pull 2026-07-04 21:30; last failure none; waiting changes 0; failed changes 0; "
                          "idle.\n"));
}

static void t_times_outside_the_calendar_are_held_at_its_ends(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_D1)->last_ok_s = INT64_MAX;
    adapter(OUTSIDE_STATUS_D1)->last_failure_s = -5;
    adapter(OUTSIDE_STATUS_D1)->last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, status_is("4 outside systems.\n"
                          "pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "website: last successful pull 2199-12-31 23:59; last failure 1970-01-01 02:00: timed out; "
                          "waiting changes 0; failed changes 0; idle.\n"
                          "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"));
}

static bool outcome_words_are(uint8_t outcome, const char *words) {
    view_bench_clear();
    adapter(OUTSIDE_STATUS_ACCESS)->last_failure_s = december_five_20_00_utc;
    adapter(OUTSIDE_STATUS_ACCESS)->last_outcome = outcome;
    strcpy(line, "access: last successful pull never; last failure 2026-12-05 22:00: ");
    strcat(line, words);
    strcat(line, "; waiting changes 0; failed changes 0; idle.\n");
    strcpy(text, "4 outside systems.\npos");
    strcat(text, idle_never);
    strcat(text, line);
    strcat(text, "website");
    strcat(text, idle_never);
    strcat(text, "viva");
    strcat(text, idle_never);
    return status_is(text);
}

static void t_every_outcome_has_its_words(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_REFUSED, "refused by the outside system"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_UNREACHABLE, "could not reach the outside system"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_TIMEOUT, "timed out"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_BAD_ANSWER, "the answer could not be read"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_TOO_LARGE, "the answer was too large"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_UNAUTHORIZED, "the credentials were refused"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_LIMITED, "the outside system asked to slow down"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_NOT_CONFIGURED, "not configured"));
}

static void t_unknown_outcomes_show_their_number(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_OK, "unknown outcome 0"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_UNKNOWN, "unknown outcome 9"));
    CHECK(test, outcome_words_are(OUTCALL_OUTCOME_LOST, "unknown outcome 10"));
    CHECK(test, outcome_words_are(255, "unknown outcome 255"));
}

static void t_not_configured_without_a_time_is_still_said(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_ICASH)->last_outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    CHECK(test, status_is("4 outside systems.\n"
                          "pos: last successful pull never; last failure not configured; waiting changes 0; failed changes 0; "
                          "idle.\n"
                          "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "website: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"));
}

static void t_another_outcome_without_a_time_is_no_failure(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_ICASH)->last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    begin_expected();
    add_idle("pos");
    add_idle("access");
    add_idle("website");
    add_idle("viva");
    CHECK(test, status_is(expected));
}

static void t_skipped_records_are_shown_when_not_zero(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_VIVA)->last_ok_s = december_five_20_00_utc;
    adapter(OUTSIDE_STATUS_VIVA)->skipped = 65535;
    adapter(OUTSIDE_STATUS_D1)->skipped = 1;
    CHECK(test, status_is("4 outside systems.\n"
                          "pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                          "website: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "skipped records 1; idle.\n"
                          "viva: last successful pull 2026-12-05 22:00; last failure none; waiting changes 0; failed changes 0; "
                          "skipped records 65535; idle.\n"));
}

static void t_the_four_systems_are_listed_in_registry_order(ctest_t *test) {
    core_str_t shown;
    bool is_error = true;
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    CHECK(test, sync_view_bench_open());
    CHECK_EQ_I64(test, sync_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, sync_view_bench_rendered(&shown, &is_error));
    CHECK(test, strstr(shown.ptr, "pos: ") < strstr(shown.ptr, "access: "));
    CHECK(test, strstr(shown.ptr, "access: ") < strstr(shown.ptr, "website: "));
    CHECK(test, strstr(shown.ptr, "website: ") < strstr(shown.ptr, "viva: "));
    CHECK(test, !is_error);
}

static void t_a_status_read_changes_no_state(ctest_t *test) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    CHECK(test, sync_view_bench_open());
    adapter(OUTSIDE_STATUS_ICASH)->last_ok_s = december_five_20_00_utc;
    CHECK_EQ_I64(test, view_bench_publish_status(), EVTEST_OK);
    CHECK_EQ_I64(test, sync_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK_EQ_I64(test, sync_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK_EQ_I64(test, outside_status_adapter_of(evtest_state(sync_view_bench_get(), "outside.status", NULL), 0)->last_ok_s,
                 december_five_20_00_utc);
}

CTEST_SUITE("sync_view_status",
            {"never_synced_says_never_and_none", t_never_synced_says_never_and_none},
            {"contract_example_in_local_time", t_contract_example_in_local_time},
            {"summer_time_is_three_hours_ahead", t_summer_time_is_three_hours_ahead},
            {"times_outside_the_calendar_are_held_at_its_ends", t_times_outside_the_calendar_are_held_at_its_ends},
            {"every_outcome_has_its_words", t_every_outcome_has_its_words},
            {"unknown_outcomes_show_their_number", t_unknown_outcomes_show_their_number},
            {"not_configured_without_a_time_is_still_said", t_not_configured_without_a_time_is_still_said},
            {"another_outcome_without_a_time_is_no_failure", t_another_outcome_without_a_time_is_no_failure},
            {"skipped_records_are_shown_when_not_zero", t_skipped_records_are_shown_when_not_zero},
            {"the_four_systems_are_listed_in_registry_order", t_the_four_systems_are_listed_in_registry_order},
            {"a_status_read_changes_no_state", t_a_status_read_changes_no_state})
