#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const sync_run_names[] = {"system"};

static const args_keys sync_status_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_RAW,
                                           .before = "Bad argument ",
                                           .after = ": get_sync_status takes no arguments."};
static const args_keys sync_run_keys = {.names = sync_run_names, .count = 1, .echo = ARGS_ECHO_RAW,
                                        .before = "Bad argument ", .after = ": sync_now takes only system."};
static const args_field sync_system_field = {.name = "system", .wrong = "Bad argument system: it must be a string."};

static void t_sync_status_shows_the_first_key(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"system\":\"till\"}", &sync_status_keys),
                 "Bad argument system: get_sync_status takes no arguments.");
    CHECK_EQ_STR(test, kit_unknown("{\"b\":1,\"a\":2}", &sync_status_keys),
                 "Bad argument b: get_sync_status takes no arguments.");
}

static void t_sync_status_cuts_a_long_key_on_a_character(ctest_t *test) {
    const char *key = kit_join(kit_repeat("a", 63), "\xc3\xa9zzz");
    CHECK_EQ_STR(test, kit_unknown(kit_object(key, "0"), &sync_status_keys),
                 kit_join(kit_join("Bad argument ", kit_repeat("a", 63)), ": get_sync_status takes no arguments."));
}

static void t_sync_run_shows_an_unknown_key(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"systems\":\"till\"}", &sync_run_keys),
                 "Bad argument systems: sync_now takes only system.");
    CHECK_EQ_STR(test, kit_unknown("{\"force\":true}", &sync_run_keys), "Bad argument force: sync_now takes only system.");
    CHECK_EQ_STR(test, kit_unknown("{\"x\":1,\"system\":2}", &sync_run_keys),
                 "Bad argument x: sync_now takes only system.");
}

static void t_raw_keeps_control_bytes_and_an_empty_key(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"a\\u0001b\\u007f\":1}", &sync_run_keys),
                 "Bad argument a\x01" "b\x7f: sync_now takes only system.");
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &sync_run_keys), "Bad argument : sync_now takes only system.");
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("b", 64), "1"), &sync_run_keys),
                 kit_join(kit_join("Bad argument ", kit_repeat("b", 64)), ": sync_now takes only system."));
}

static void t_sync_run_null_system_is_a_wrong_type(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"system\":null}");
    core_str_t system = {NULL, 0};
    CHECK(test, args_known(reader, &sync_run_keys));
    CHECK_EQ_U64(test, args_string(reader, &sync_system_field, &system), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "Bad argument system: it must be a string.");
    CHECK(test, system.ptr == NULL);
}

static bool sync_run_leading_system_is_wrong(const args_reader *reader) {
    core_str_t first = json_key_at(reader->root, 0);
    return core_str_eq(first, core_str_from_cstr("system")) && json_type(json_at(reader->root, 0)) != JSON_STRING;
}

static const char *sync_run_answer(const char *json) {
    args_reader *reader = args_kit_open(json);
    core_str_t system = {NULL, 0};
    if (sync_run_leading_system_is_wrong(reader)) (void)args_string(reader, &sync_system_field, &system);
    (void)args_known(reader, &sync_run_keys);
    (void)args_string(reader, &sync_system_field, &system);
    return args_kit_text();
}

static void t_sync_run_order_of_key_and_value_is_expressible(ctest_t *test) {
    CHECK_EQ_STR(test, sync_run_answer("{\"x\":1,\"system\":2}"), "Bad argument x: sync_now takes only system.");
    CHECK_EQ_STR(test, sync_run_answer("{\"system\":2,\"x\":1}"), "Bad argument system: it must be a string.");
    CHECK_EQ_STR(test, sync_run_answer("{\"system\":\"till\",\"x\":1}"), "Bad argument x: sync_now takes only system.");
    CHECK_EQ_STR(test, sync_run_answer("{\"system\":3}"), "Bad argument system: it must be a string.");
    CHECK_EQ_STR(test, sync_run_answer("{\"system\":\"till\"}"), "");
}

static void t_sync_value_echo_is_cut_to_64_bytes(ctest_t *test) {
    args_reader *reader = args_kit_open(kit_object("system", kit_join(kit_join("\"", kit_repeat("b", 68)), "\"")));
    core_str_t system = {NULL, 0};
    CHECK_EQ_U64(test, args_string(reader, &sync_system_field, &system), ARGS_GIVEN);
    args_fail(reader, "Bad argument system: no outside system is named \"");
    args_put_shown(reader->text, system, ARGS_ECHO_RAW);
    core_buf_put_str(reader->text, core_str_from_cstr("\"; the names are shop, till, doors."));
    CHECK_EQ_STR(test, args_kit_text(),
                 kit_join(kit_join("Bad argument system: no outside system is named \"", kit_repeat("b", 64)),
                          "\"; the names are shop, till, doors."));
}

CTEST_SUITE("args_echo_raw", {"sync_status_shows_the_first_key", t_sync_status_shows_the_first_key},
            {"sync_status_cuts_a_long_key_on_a_character", t_sync_status_cuts_a_long_key_on_a_character},
            {"sync_run_shows_an_unknown_key", t_sync_run_shows_an_unknown_key},
            {"raw_keeps_control_bytes_and_an_empty_key", t_raw_keeps_control_bytes_and_an_empty_key},
            {"sync_run_null_system_is_a_wrong_type", t_sync_run_null_system_is_a_wrong_type},
            {"sync_run_order_of_key_and_value_is_expressible", t_sync_run_order_of_key_and_value_is_expressible},
            {"sync_value_echo_is_cut_to_64_bytes", t_sync_value_echo_is_cut_to_64_bytes})
