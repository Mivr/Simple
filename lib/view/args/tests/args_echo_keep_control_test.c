#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const money_get_names[] = {"date", "event_id"};
static const char *const money_list_names[] = {"from_date", "to_date", "offset"};
static const char *const money_set_names[] = {"date", "expected", "low", "high", "bar", "door"};
static const char *const cash_balance_names[] = {"date"};
static const char *const cash_counts_names[] = {"from_date", "to_date", "offset"};

static const args_keys money_get_keys = {.names = money_get_names, .count = 2, .echo = ARGS_ECHO_KEEP_CONTROL,
                                         .before = "unknown argument: ", .after = "."};
static const args_keys money_list_keys = {.names = money_list_names, .count = 3, .echo = ARGS_ECHO_KEEP_CONTROL,
                                          .before = "unknown argument: ", .after = "."};
static const args_keys money_set_keys = {.names = money_set_names, .count = 6, .echo = ARGS_ECHO_KEEP_CONTROL,
                                         .before = "unknown argument: ", .after = "."};
static const args_keys cash_balance_keys = {.names = cash_balance_names, .count = 1,
                                            .echo = ARGS_ECHO_KEEP_CONTROL, .before = "unknown argument: ",
                                            .after = "."};
static const args_keys cash_counts_keys = {.names = cash_counts_names, .count = 3, .echo = ARGS_ECHO_KEEP_CONTROL,
                                           .before = "unknown argument: ", .after = "."};

static void t_money_unknown_key_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"2026-12-05\",\"night\":1}", &money_get_keys),
                 "unknown argument: night.");
    CHECK_EQ_STR(test, kit_unknown("{\"from\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}", &money_list_keys),
                 "unknown argument: from.");
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"2026-12-05\",\"expected\":1,\"source\":2}", &money_set_keys),
                 "unknown argument: source.");
}

static void t_money_cuts_a_long_key_on_a_character(ctest_t *test) {
    const char *key = kit_join("x", kit_repeat("\xc3\xa9", 32));
    CHECK_EQ_STR(test, kit_unknown(kit_object(key, "1"), &money_get_keys),
                 kit_join(kit_join("unknown argument: x", kit_repeat("\xc3\xa9", 31)), "."));
}

static void t_cash_unknown_key_comes_before_any_value(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"colour\":1,\"date\":\"bad\"}", &cash_balance_keys),
                 "unknown argument: colour.");
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"bad\",\"colour\":1}", &cash_balance_keys),
                 "unknown argument: colour.");
}

static void t_cash_cuts_a_long_key_to_64_bytes_on_a_character(ctest_t *test) {
    const char *key = kit_join("a", kit_repeat("\xd0\x96", 40));
    CHECK_EQ_STR(test, kit_unknown(kit_object(key, "1"), &cash_balance_keys),
                 kit_join(kit_join("unknown argument: a", kit_repeat("\xd0\x96", 31)), "."));
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("b", 70), "1"), &cash_counts_keys),
                 kit_join(kit_join("unknown argument: ", kit_repeat("b", 64)), "."));
}

static void t_keep_control_keeps_control_bytes_and_marks_no_cut(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"a\\u0001b\\nc\\u007f\":1}", &money_get_keys),
                 "unknown argument: a\x01" "b\nc\x7f.");
    CHECK_EQ_STR(test, kit_unknown("{\"\\t\":1}", &cash_counts_keys), "unknown argument: \t.");
}

static void t_keep_control_shows_an_empty_key_as_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &money_get_keys), "unknown argument: .");
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &cash_balance_keys), "unknown argument: .");
}

CTEST_SUITE("args_echo_keep_control", {"money_unknown_key_of_each_action", t_money_unknown_key_of_each_action},
            {"money_cuts_a_long_key_on_a_character", t_money_cuts_a_long_key_on_a_character},
            {"cash_unknown_key_comes_before_any_value", t_cash_unknown_key_comes_before_any_value},
            {"cash_cuts_a_long_key_to_64_bytes_on_a_character", t_cash_cuts_a_long_key_to_64_bytes_on_a_character},
            {"keep_control_keeps_control_bytes_and_marks_no_cut", t_keep_control_keeps_control_bytes_and_marks_no_cut},
            {"keep_control_shows_an_empty_key_as_nothing", t_keep_control_shows_an_empty_key_as_nothing})
