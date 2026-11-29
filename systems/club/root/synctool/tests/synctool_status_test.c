#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/synctool/tests/stfx.h"

static const int64_t december_five_20_00_utc = 1796500800;
static const int64_t december_five_19_58_10_utc = 1796500690;
static const int64_t july_four_18_30_utc = 1783189800;

static const char *status_text(bool *is_error) {
    return stfx_call(STFX_TOOL_STATUS, NULL, is_error);
}

static bool open_till(void) {
    const club_adapter_t *one[] = {&stfx_till};
    return stfx_open(one, 1);
}

static void check_till_line(ctest_t *t, const club_sync_status_t *st, const char *expected) {
    bool is_error = true;
    CHECK(t, open_till());
    CHECK(t, stfx_set_status(STFX_SLICE_TILL, st));
    CHECK_EQ_STR(t, status_text(&is_error), expected);
    CHECK(t, !is_error);
}

static void t_no_adapters_is_one_line(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_open(NULL, 0));
    CHECK_EQ_STR(t, status_text(&is_error), "No outside systems are connected.\n");
    CHECK(t, !is_error);
}

static void t_never_synced_says_never_and_none(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(0);
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                    "idle.\n");
}

static void t_contract_example_in_local_time(ctest_t *t) {
    const club_adapter_t *two[] = {&stfx_till, &stfx_doors};
    club_sync_status_t till = stfx_quiet_status(december_five_20_00_utc);
    club_sync_status_t doors = stfx_quiet_status(0);
    bool is_error = true;
    doors.last_failure_utc = december_five_19_58_10_utc;
    doors.last_outcome = CLUB_NET_UNAUTHORIZED;
    doors.waiting_changes = 3;
    doors.failed_changes = 1;
    doors.in_flight = 1;
    CHECK(t, stfx_open(two, 2));
    CHECK(t, stfx_set_status(STFX_SLICE_TILL, &till));
    CHECK(t, stfx_set_status(STFX_SLICE_DOORS, &doors));
    CHECK_EQ_STR(t, status_text(&is_error),
                 "2 outside systems.\n"
                 "till: last successful pull 2026-12-05 22:00; last failure none; waiting changes 0; failed changes "
                 "0; idle.\n"
                 "doors: last successful pull never; last failure 2026-12-05 21:58: the credentials were refused; "
                 "waiting changes 3; failed changes 1; a call is running now.\n");
    CHECK(t, !is_error);
}

static void t_summer_time_is_three_hours_ahead(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(july_four_18_30_utc);
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull 2026-07-04 21:30; last failure none; waiting changes 0; failed changes "
                    "0; idle.\n");
}

static void t_times_outside_the_calendar_are_held_at_its_ends(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(INT64_MAX);
    st.last_failure_utc = -5;
    st.last_outcome = CLUB_NET_TIMEOUT;
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull 2199-12-31 23:59; last failure 1970-01-01 02:00: timed out; waiting "
                    "changes 0; failed changes 0; idle.\n");
}

static void check_outcome_words(ctest_t *t, uint8_t outcome, const char *words) {
    static char expected[512];
    club_sync_status_t st = stfx_quiet_status(0);
    st.last_failure_utc = december_five_20_00_utc;
    st.last_outcome = outcome;
    strcpy(expected, "1 outside system.\ntill: last successful pull never; last failure 2026-12-05 22:00: ");
    strcat(expected, words);
    strcat(expected, "; waiting changes 0; failed changes 0; idle.\n");
    check_till_line(t, &st, expected);
}

static void t_every_outcome_has_its_words(ctest_t *t) {
    check_outcome_words(t, CLUB_NET_REFUSED, "refused by the outside system");
    check_outcome_words(t, CLUB_NET_UNREACHABLE, "could not reach the outside system");
    check_outcome_words(t, CLUB_NET_TIMEOUT, "timed out");
    check_outcome_words(t, CLUB_NET_BAD_ANSWER, "the answer could not be read");
    check_outcome_words(t, CLUB_NET_TOO_LARGE, "the answer was too large");
    check_outcome_words(t, CLUB_NET_UNAUTHORIZED, "the credentials were refused");
    check_outcome_words(t, CLUB_NET_LIMITED, "the outside system asked to slow down");
    check_outcome_words(t, CLUB_NET_NOT_CONFIGURED, "not configured");
}

static void t_unknown_outcomes_show_their_number(ctest_t *t) {
    check_outcome_words(t, CLUB_NET_OK, "unknown outcome 0");
    check_outcome_words(t, CLUB_NET_NOT_CONFIGURED + 1, "unknown outcome 9");
    check_outcome_words(t, 255, "unknown outcome 255");
}

static void t_not_configured_without_a_time_is_still_said(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(0);
    st.last_outcome = CLUB_NET_NOT_CONFIGURED;
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull never; last failure not configured; waiting changes 0; failed "
                    "changes 0; idle.\n");
}

static void t_another_outcome_without_a_time_is_no_failure(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(0);
    st.last_outcome = CLUB_NET_TIMEOUT;
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                    "idle.\n");
}

static void t_skipped_records_are_shown_when_not_zero(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(december_five_20_00_utc);
    st.skipped_records = 65535;
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull 2026-12-05 22:00; last failure none; waiting changes 0; failed changes "
                    "0; skipped records 65535; idle.\n");
}

static void t_largest_counts_are_shown_whole(ctest_t *t) {
    club_sync_status_t st = stfx_quiet_status(0);
    st.waiting_changes = UINT32_MAX;
    st.failed_changes = UINT32_MAX - 1u;
    st.skipped_records = 1;
    st.in_flight = 255;
    check_till_line(t, &st,
                    "1 outside system.\n"
                    "till: last successful pull never; last failure none; waiting changes 4294967295; failed changes "
                    "4294967294; skipped records 1; a call is running now.\n");
}

static void t_three_adapters_in_registry_order(ctest_t *t) {
    const club_adapter_t *three[] = {&stfx_shop, &stfx_till, &stfx_doors};
    club_sync_status_t doors = stfx_quiet_status(december_five_20_00_utc);
    bool is_error = true;
    doors.waiting_changes = 2;
    CHECK(t, stfx_open(three, 3));
    CHECK(t, stfx_set_status(STFX_SLICE_DOORS, &doors));
    CHECK_EQ_STR(t, status_text(&is_error),
                 "3 outside systems.\n"
                 "shop: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                 "till: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                 "doors: last successful pull 2026-12-05 22:00; last failure none; waiting changes 2; failed changes "
                 "0; idle.\n");
    CHECK(t, !is_error);
}

static void t_missing_slice_or_refused_status_is_unavailable(ctest_t *t) {
    const club_adapter_t *three[] = {&stfx_lost, &stfx_doors, &stfx_mute};
    bool is_error = true;
    CHECK(t, stfx_open(three, 3));
    CHECK_EQ_STR(t, status_text(&is_error),
                 "3 outside systems.\n"
                 "lost: status unavailable.\n"
                 "doors: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
                 "mute: status unavailable.\n");
    CHECK(t, !is_error);
}

static void t_status_submits_nothing(ctest_t *t) {
    const club_adapter_t *two[] = {&stfx_till, &stfx_doors};
    bool is_error = true;
    CHECK(t, stfx_open(two, 2));
    CHECK(t, status_text(&is_error) != NULL);
    CHECK(t, stfx_call(STFX_TOOL_STATUS, "{}", &is_error) != NULL);
    CHECK_EQ_U64(t, stfx_submits(), 0);
    CHECK_EQ_U64(t, stfx_signals(), 0);
}

static void t_any_argument_is_refused_by_name(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_till());
    CHECK_EQ_STR(t, stfx_call(STFX_TOOL_STATUS, "{\"system\":\"till\",\"x\":1}", &is_error),
                 "Bad argument system: get_sync_status takes no arguments.");
    CHECK(t, is_error);
}

static void t_a_long_argument_name_is_cut_on_a_character(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_till());
    CHECK_EQ_STR(t,
                 stfx_call(STFX_TOOL_STATUS,
                           "{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xc3\xa9zzz\":0}",
                           &is_error),
                 "Bad argument aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: get_sync_status "
                 "takes no arguments.");
    CHECK(t, is_error);
}

static void t_unbound_fails(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_open_unbound());
    CHECK_EQ_STR(t, status_text(&is_error), "Failed: the sync status is not available.");
    CHECK(t, is_error);
}

static void t_null_context_fails(ctest_t *t) {
    char text[128];
    core_buf_t buf;
    bool is_error = false;
    CHECK(t, core_buf_init(&buf, text, sizeof text));
    CHECK(t, synctool_toolset.tools[STFX_TOOL_STATUS].call(NULL, NULL, &buf, &is_error));
    CHECK_EQ_STR(t, core_buf_cstr(&buf), "Failed: the sync status is not available.");
    CHECK(t, is_error);
}

static void t_bad_call_arguments_return_false(ctest_t *t) {
    char text[128];
    core_buf_t buf;
    bool is_error = false;
    CHECK(t, open_till());
    CHECK(t, core_buf_init(&buf, text, sizeof text));
    CHECK(t, !synctool_toolset.tools[STFX_TOOL_STATUS].call(stfx_ctx(), NULL, NULL, &is_error));
    CHECK(t, !synctool_toolset.tools[STFX_TOOL_STATUS].call(stfx_ctx(), NULL, &buf, NULL));
    CHECK(t, !stfx_call_into(STFX_TOOL_STATUS, "[]", text, sizeof text, &is_error));
    CHECK(t, !stfx_call_into(STFX_TOOL_STATUS, "7", text, sizeof text, &is_error));
}

static void t_text_too_small_returns_false(ctest_t *t) {
    char text[64];
    bool is_error = false;
    CHECK(t, open_till());
    CHECK(t, !stfx_call_into(STFX_TOOL_STATUS, NULL, text, sizeof text, &is_error));
    CHECK(t, stfx_call_into(STFX_TOOL_STATUS, NULL, text, 0, &is_error) == false);
}

CTEST_SUITE("synctool_status",
    {"no_adapters_is_one_line", t_no_adapters_is_one_line},
    {"never_synced_says_never_and_none", t_never_synced_says_never_and_none},
    {"contract_example_in_local_time", t_contract_example_in_local_time},
    {"summer_time_is_three_hours_ahead", t_summer_time_is_three_hours_ahead},
    {"times_outside_the_calendar_are_held_at_its_ends", t_times_outside_the_calendar_are_held_at_its_ends},
    {"every_outcome_has_its_words", t_every_outcome_has_its_words},
    {"unknown_outcomes_show_their_number", t_unknown_outcomes_show_their_number},
    {"not_configured_without_a_time_is_still_said", t_not_configured_without_a_time_is_still_said},
    {"another_outcome_without_a_time_is_no_failure", t_another_outcome_without_a_time_is_no_failure},
    {"skipped_records_are_shown_when_not_zero", t_skipped_records_are_shown_when_not_zero},
    {"largest_counts_are_shown_whole", t_largest_counts_are_shown_whole},
    {"three_adapters_in_registry_order", t_three_adapters_in_registry_order},
    {"missing_slice_or_refused_status_is_unavailable", t_missing_slice_or_refused_status_is_unavailable},
    {"status_submits_nothing", t_status_submits_nothing},
    {"any_argument_is_refused_by_name", t_any_argument_is_refused_by_name},
    {"a_long_argument_name_is_cut_on_a_character", t_a_long_argument_name_is_cut_on_a_character},
    {"unbound_fails", t_unbound_fails},
    {"null_context_fails", t_null_context_fails},
    {"bad_call_arguments_return_false", t_bad_call_arguments_return_false},
    {"text_too_small_returns_false", t_text_too_small_returns_false})
