#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/synctool/tests/stfx.h"

static const int64_t december_five_20_00_utc = 1796500800;

static const char idle_never[] =
    ": last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n";

static bool open_three(void) {
    const club_adapter_t *three[] = {&stfx_shop, &stfx_till, &stfx_doors};
    return stfx_open(three, 3);
}

static const char *sync_now(const char *args, bool *is_error) {
    return stfx_call(STFX_TOOL_NOW, args, is_error);
}

static void check_signal(ctest_t *t, size_t i, uint8_t adapter) {
    CHECK_EQ_U64(t, stfx_signal_type(i), CLUB_NET_WANTED);
    CHECK_EQ_U64(t, stfx_signal_adapter(i), adapter);
}

static void check_refused_before_submitting(ctest_t *t, const char *args, const char *expected) {
    bool is_error = false;
    CHECK(t, open_three());
    CHECK_EQ_STR(t, sync_now(args, &is_error), expected);
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_submits(), 0);
    CHECK_EQ_U64(t, stfx_signals(), 0);
}

static void t_one_system_named_in_another_case(ctest_t *t) {
    club_sync_status_t till = stfx_quiet_status(december_five_20_00_utc);
    bool is_error = true;
    till.waiting_changes = 1;
    CHECK(t, open_three());
    CHECK(t, stfx_set_status(STFX_SLICE_TILL, &till));
    CHECK_EQ_STR(t, sync_now("{\"system\":\"TiLL\"}", &is_error),
                 "Requested a sync of till; it runs in the background.\n"
                 "till: last successful pull 2026-12-05 22:00; last failure none; waiting changes 1; failed changes "
                 "0; idle.\n");
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_submits(), 1);
    CHECK_EQ_U64(t, stfx_signals(), 1);
    check_signal(t, 0, STFX_ID_TILL);
}

static void t_all_systems_in_registry_order(ctest_t *t) {
    static char expected[1024];
    bool is_error = true;
    CHECK(t, open_three());
    strcpy(expected, "Requested a sync of shop, till, doors; it runs in the background.\nshop");
    strcat(expected, idle_never);
    strcat(expected, "till");
    strcat(expected, idle_never);
    strcat(expected, "doors");
    strcat(expected, idle_never);
    CHECK_EQ_STR(t, sync_now(NULL, &is_error), expected);
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_submits(), 3);
    CHECK_EQ_U64(t, stfx_signals(), 3);
    check_signal(t, 0, STFX_ID_SHOP);
    check_signal(t, 1, STFX_ID_TILL);
    check_signal(t, 2, STFX_ID_DOORS);
}

static void t_empty_arguments_sync_all(ctest_t *t) {
    bool is_error = true;
    CHECK(t, open_three());
    CHECK(t, sync_now("{}", &is_error) != NULL);
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_signals(), 3);
}

static void t_asking_again_asks_again(ctest_t *t) {
    static char first[1024];
    bool is_error = true;
    CHECK(t, open_three());
    strcpy(first, sync_now("{\"system\":\"doors\"}", &is_error));
    CHECK_EQ_STR(t, sync_now("{\"system\":\"doors\"}", &is_error), first);
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_signals(), 2);
    check_signal(t, 0, STFX_ID_DOORS);
    check_signal(t, 1, STFX_ID_DOORS);
}

static void t_status_line_shows_an_unavailable_system(ctest_t *t) {
    const club_adapter_t *two[] = {&stfx_till, &stfx_lost};
    bool is_error = true;
    CHECK(t, stfx_open(two, 2));
    CHECK_EQ_STR(t, sync_now("{\"system\":\"lost\"}", &is_error),
                 "Requested a sync of lost; it runs in the background.\nlost: status unavailable.\n");
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_submits(), 1);
    CHECK_EQ_U64(t, stfx_signals(), 0);
}

static void t_system_must_be_a_string(ctest_t *t) {
    check_refused_before_submitting(t, "{\"system\":3}", "Bad argument system: it must be a string.");
    check_refused_before_submitting(t, "{\"system\":null}", "Bad argument system: it must be a string.");
}

static void t_unknown_system_lists_the_names(ctest_t *t) {
    check_refused_before_submitting(t, "{\"system\":\"bar\"}",
                                    "Bad argument system: no outside system is named \"bar\"; the names are shop, "
                                    "till, doors.");
    check_refused_before_submitting(t, "{\"system\":\"\"}",
                                    "Bad argument system: no outside system is named \"\"; the names are shop, till, "
                                    "doors.");
}

static void t_unknown_system_is_cut_in_the_answer(ctest_t *t) {
    check_refused_before_submitting(t,
                                    "{\"system\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
                                    "\"}",
                                    "Bad argument system: no outside system is named \"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
                                    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"; the names are shop, till, doors.");
}

static void t_a_name_that_differs_by_more_than_case_is_unknown(ctest_t *t) {
    check_refused_before_submitting(t, "{\"system\":\"till \"}",
                                    "Bad argument system: no outside system is named \"till \"; the names are shop, "
                                    "till, doors.");
}

static void t_another_key_is_refused_first(ctest_t *t) {
    check_refused_before_submitting(t, "{\"systems\":\"till\"}", "Bad argument systems: sync_now takes only system.");
    check_refused_before_submitting(t, "{\"force\":true,\"system\":\"till\"}",
                                    "Bad argument force: sync_now takes only system.");
    check_refused_before_submitting(t, "{\"system\":\"till\",\"force\":true}",
                                    "Bad argument force: sync_now takes only system.");
}

static void t_no_adapters_is_refused(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_open(NULL, 0));
    CHECK_EQ_STR(t, sync_now("{\"system\":\"till\"}", &is_error), "Refused: no outside systems are connected.");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, sync_now(NULL, &is_error), "Refused: no outside systems are connected.");
    CHECK_EQ_U64(t, stfx_submits(), 0);
}

static void t_unbound_fails_before_submitting(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_open_unbound());
    CHECK_EQ_STR(t, sync_now(NULL, &is_error), "Failed: the sync status is not available.");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, sync_now("{\"system\":4}", &is_error), "Bad argument system: it must be a string.");
    CHECK_EQ_U64(t, stfx_submits(), 0);
}

static void t_a_failed_submit_stops_the_rest(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_three());
    stfx_fail_submits_from(1, CLUB_SUBMIT_FAILED);
    CHECK_EQ_STR(t, sync_now(NULL, &is_error),
                 "Failed: the sync request for till could not be recorded; nothing more was requested.");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_submits(), 2);
    CHECK_EQ_U64(t, stfx_signals(), 1);
    check_signal(t, 0, STFX_ID_SHOP);
}

static void t_too_many_facts_is_a_failed_submit(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_three());
    stfx_fail_submits_from(0, CLUB_SUBMIT_TOO_MANY_FACTS);
    CHECK_EQ_STR(t, sync_now("{\"system\":\"doors\"}", &is_error),
                 "Failed: the sync request for doors could not be recorded; nothing more was requested.");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_submits(), 1);
    CHECK_EQ_U64(t, stfx_signals(), 0);
}

static void t_bad_command_is_a_failed_submit(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_three());
    stfx_fail_submits_from(0, CLUB_SUBMIT_BAD_COMMAND);
    CHECK_EQ_STR(t, sync_now("{\"system\":\"shop\"}", &is_error),
                 "Failed: the sync request for shop could not be recorded; nothing more was requested.");
    CHECK(t, is_error);
}

static void t_bad_call_arguments_return_false(ctest_t *t) {
    char text[128];
    core_buf_t buf;
    bool is_error = false;
    CHECK(t, open_three());
    CHECK(t, core_buf_init(&buf, text, sizeof text));
    CHECK(t, !synctool_toolset.tools[STFX_TOOL_NOW].call(stfx_ctx(), NULL, NULL, &is_error));
    CHECK(t, !synctool_toolset.tools[STFX_TOOL_NOW].call(stfx_ctx(), NULL, &buf, NULL));
    CHECK(t, !stfx_call_into(STFX_TOOL_NOW, "[\"till\"]", text, sizeof text, &is_error));
    CHECK(t, !stfx_call_into(STFX_TOOL_NOW, "\"till\"", text, sizeof text, &is_error));
    CHECK_EQ_U64(t, stfx_submits(), 0);
}

static void t_text_too_small_returns_false_after_asking(ctest_t *t) {
    char text[48];
    bool is_error = false;
    CHECK(t, open_three());
    CHECK(t, !stfx_call_into(STFX_TOOL_NOW, NULL, text, sizeof text, &is_error));
    CHECK_EQ_U64(t, stfx_signals(), 3);
}

CTEST_SUITE("synctool_now",
    {"one_system_named_in_another_case", t_one_system_named_in_another_case},
    {"all_systems_in_registry_order", t_all_systems_in_registry_order},
    {"empty_arguments_sync_all", t_empty_arguments_sync_all},
    {"asking_again_asks_again", t_asking_again_asks_again},
    {"status_line_shows_an_unavailable_system", t_status_line_shows_an_unavailable_system},
    {"system_must_be_a_string", t_system_must_be_a_string},
    {"unknown_system_lists_the_names", t_unknown_system_lists_the_names},
    {"unknown_system_is_cut_in_the_answer", t_unknown_system_is_cut_in_the_answer},
    {"a_name_that_differs_by_more_than_case_is_unknown", t_a_name_that_differs_by_more_than_case_is_unknown},
    {"another_key_is_refused_first", t_another_key_is_refused_first},
    {"no_adapters_is_refused", t_no_adapters_is_refused},
    {"unbound_fails_before_submitting", t_unbound_fails_before_submitting},
    {"a_failed_submit_stops_the_rest", t_a_failed_submit_stops_the_rest},
    {"too_many_facts_is_a_failed_submit", t_too_many_facts_is_a_failed_submit},
    {"bad_command_is_a_failed_submit", t_bad_command_is_a_failed_submit},
    {"bad_call_arguments_return_false", t_bad_call_arguments_return_false},
    {"text_too_small_returns_false_after_asking", t_text_too_small_returns_false_after_asking})
