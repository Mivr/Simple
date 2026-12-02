#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char invalid_tail[] = "ab\xff\xfe\x80";

static void t_shown_max_and_prefixed_max_are_the_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, ARGS_SHOWN_MAX, 64);
    CHECK_EQ_U64(test, ARGS_PREFIXED_MAX, 127);
}

static void t_none_writes_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_shown("abc", 3, ARGS_ECHO_NONE), "");
    CHECK_EQ_STR(test, kit_shown("", 0, ARGS_ECHO_NONE), "");
}

static void t_an_echo_outside_the_rules_writes_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_shown("abc", 3, 6), "");
    CHECK_EQ_STR(test, kit_shown("abc", 3, 255), "");
}

static void t_invalid_utf8_is_copied_byte_for_byte_when_short(ctest_t *test) {
    CHECK_EQ_STR(test, kit_shown(invalid_tail, 5, ARGS_ECHO_RAW), invalid_tail);
    CHECK_EQ_STR(test, kit_shown(invalid_tail, 5, ARGS_ECHO_KEEP_CONTROL), invalid_tail);
    CHECK_EQ_STR(test, kit_shown(invalid_tail, 5, ARGS_ECHO_QUESTION), invalid_tail);
    CHECK_EQ_STR(test, kit_shown(invalid_tail, 5, ARGS_ECHO_MARK_CUT), invalid_tail);
    CHECK_EQ_STR(test, kit_shown(invalid_tail, 5, ARGS_ECHO_SPACE_DASH), invalid_tail);
}

static void t_a_run_of_continuation_bytes_cuts_back_to_nothing(ctest_t *test) {
    const char *run = kit_repeat("\x80", 70);
    CHECK_EQ_STR(test, kit_shown(run, 70, ARGS_ECHO_RAW), "");
    CHECK_EQ_STR(test, kit_shown(run, 70, ARGS_ECHO_KEEP_CONTROL), "");
    CHECK_EQ_STR(test, kit_shown(run, 70, ARGS_ECHO_QUESTION), "");
    CHECK_EQ_STR(test, kit_shown(run, 70, ARGS_ECHO_MARK_CUT), "...");
    CHECK_EQ_STR(test, kit_shown(run, 70, ARGS_ECHO_SPACE_DASH), "-...");
}

static void t_a_cut_backs_over_continuation_bytes_only(ctest_t *test) {
    const char *value = kit_join(kit_repeat("a", 62), "\xf0\x9f\x98\x80zz");
    CHECK_EQ_STR(test, kit_shown(value, 68, ARGS_ECHO_RAW), kit_repeat("a", 62));
    value = kit_join(kit_repeat("a", 60), "\xf0\x9f\x98\x80zz");
    CHECK_EQ_STR(test, kit_shown(value, 66, ARGS_ECHO_RAW), kit_join(kit_repeat("a", 60), "\xf0\x9f\x98\x80"));
    value = kit_join(kit_repeat("a", 61), "\xf0\x9f\x98\x80");
    CHECK_EQ_STR(test, kit_shown(value, 65, ARGS_ECHO_QUESTION), kit_repeat("a", 61));
    value = kit_join(kit_repeat("a", 64), "\x80");
    CHECK_EQ_STR(test, kit_shown(value, 65, ARGS_ECHO_KEEP_CONTROL), kit_repeat("a", 63));
}

static void t_exactly_64_bytes_are_shown_whole_without_a_mark(ctest_t *test) {
    const char *value = kit_join(kit_repeat("a", 63), "\xc3");
    CHECK_EQ_STR(test, kit_shown(value, 64, ARGS_ECHO_MARK_CUT), value);
    CHECK_EQ_STR(test, kit_shown(value, 64, ARGS_ECHO_SPACE_DASH), value);
}

static void t_every_rule_on_one_control_heavy_value(ctest_t *test) {
    static const char value[] = "\x01\x1f\x7f\x20~";
    CHECK_EQ_MEM(test, kit_shown(value, 5, ARGS_ECHO_RAW), 5, value, 5);
    CHECK_EQ_MEM(test, kit_shown(value, 5, ARGS_ECHO_KEEP_CONTROL), 5, value, 5);
    CHECK_EQ_STR(test, kit_shown(value, 5, ARGS_ECHO_QUESTION), "??? ~");
    CHECK_EQ_STR(test, kit_shown(value, 5, ARGS_ECHO_MARK_CUT), "??? ~");
    CHECK_EQ_STR(test, kit_shown(value, 5, ARGS_ECHO_SPACE_DASH), "  \x7f ~");
}

static void t_a_null_value_is_an_empty_one(ctest_t *test) {
    CHECK_EQ_STR(test, kit_shown(NULL, 5, ARGS_ECHO_RAW), "");
    CHECK_EQ_STR(test, kit_shown(NULL, 0, ARGS_ECHO_SPACE_DASH), "-");
}

static void t_a_null_text_is_ignored(ctest_t *test) {
    args_put_shown(NULL, core_str_from_cstr("abc"), ARGS_ECHO_RAW);
    CHECK(test, true);
}

static void t_a_full_text_keeps_its_overflow(ctest_t *test) {
    char storage[4];
    core_buf_t text;
    CHECK(test, core_buf_init(&text, storage, sizeof storage));
    args_put_shown(&text, core_str_from_cstr("abc"), ARGS_ECHO_RAW);
    CHECK(test, !core_buf_overflow(&text));
    args_put_shown(&text, core_str_from_cstr("d"), ARGS_ECHO_QUESTION);
    CHECK(test, core_buf_overflow(&text));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "abc");
}

CTEST_SUITE("args_shown",
            {"shown_max_and_prefixed_max_are_the_contract_values",
             t_shown_max_and_prefixed_max_are_the_contract_values},
            {"none_writes_nothing", t_none_writes_nothing},
            {"an_echo_outside_the_rules_writes_nothing", t_an_echo_outside_the_rules_writes_nothing},
            {"invalid_utf8_is_copied_byte_for_byte_when_short", t_invalid_utf8_is_copied_byte_for_byte_when_short},
            {"a_run_of_continuation_bytes_cuts_back_to_nothing", t_a_run_of_continuation_bytes_cuts_back_to_nothing},
            {"a_cut_backs_over_continuation_bytes_only", t_a_cut_backs_over_continuation_bytes_only},
            {"exactly_64_bytes_are_shown_whole_without_a_mark", t_exactly_64_bytes_are_shown_whole_without_a_mark},
            {"every_rule_on_one_control_heavy_value", t_every_rule_on_one_control_heavy_value},
            {"a_null_value_is_an_empty_one", t_a_null_value_is_an_empty_one},
            {"a_null_text_is_ignored", t_a_null_text_is_ignored},
            {"a_full_text_keeps_its_overflow", t_a_full_text_keeps_its_overflow})
