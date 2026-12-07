#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const books_lines_names[] = {"account", "statement_id", "lines"};
static const char *const books_line_names[] = {"booked_date", "amount", "bank_ref",   "seq",  "value_date",
                                               "balance_after", "kind", "subtype",    "rows", "night",
                                               "name",          "reference", "party_account"};
static const char *const shifts_list_names[] = {"event_id", "date", "from_date", "to_date", "person", "offset"};
static const char *const shifts_mine_names[] = {"offset"};
static const char *const shifts_set_position_names[] = {"id", "name", "pay_cents"};

static const args_keys books_lines_keys = {.names = books_lines_names, .count = 3, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument: ", .after = "."};
static const args_keys books_line_keys = {.names = books_line_names, .count = 13, .echo = ARGS_ECHO_QUESTION,
                                          .before = "unknown argument: ", .after = "."};
static const args_keys shifts_list_keys = {
    .names = shifts_list_names, .count = 6, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
    .after = "; the arguments are event_id, date, from_date, to_date, person, offset"};
static const args_keys shifts_mine_keys = {.names = shifts_mine_names, .count = 1, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument ", .after = "; the arguments are offset"};
static const args_keys shifts_set_position_keys = {.names = shifts_set_position_names, .count = 3,
                                                   .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                                   .after = "; the arguments are id, name, pay_cents"};
static const args_keys shifts_positions_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_QUESTION,
                                                .before = "unknown argument ",
                                                .after = "; the tool takes no arguments"};

static const char *line_answer(const char *json, const char *prefix) {
    args_reader *reader = args_kit_open(json);
    const json_value_t *lines = NULL;
    if (reader == NULL || !args_known(reader, &books_lines_keys)) return "kit: the top level failed";
    lines = args_value(reader, "lines");
    for (size_t index = 0; index < json_len(lines); index++) {
        if (!args_known_in(reader, json_at(lines, index), &books_line_keys, core_str_from_cstr(prefix))) break;
    }
    return args_kit_text();
}

static void t_books_unknown_key_of_a_line_carries_its_prefix(ctest_t *test) {
    CHECK_EQ_STR(test, line_answer("{\"statement_id\":1,\"lines\":[{\"amount\":1,\"note\":2}]}", "lines[0]."),
                 "unknown argument: lines[0].note.");
    CHECK_EQ_STR(test, line_answer("{\"lines\":[{\"amount\":1},{\"seq\":2,\"x\\u0001\":3}]}", "lines[1]."),
                 "unknown argument: lines[1].x?.");
    CHECK_EQ_STR(test, line_answer("{\"lines\":[{\"amount\":1},{\"seq\":2}]}", "lines[0]."), "");
}

static void t_books_prefix_and_key_are_cut_together(ctest_t *test) {
    const char *json = kit_join(kit_join("{\"lines\":[", kit_object(kit_repeat("n", 200), "1")), "]}");
    CHECK_EQ_STR(test, line_answer(json, "lines[12]."),
                 kit_join(kit_join("unknown argument: lines[12].", kit_repeat("n", 54)), "."));
    json = kit_join(kit_join("{\"lines\":[", kit_object(kit_join(kit_repeat("n", 52), "\xd0\xb6\xd0\xb6"), "1")), "]}");
    CHECK_EQ_STR(test, line_answer(json, "lines[12]."),
                 kit_join(kit_join("unknown argument: lines[12].", kit_repeat("n", 52)), "\xd0\xb6."));
    json = kit_join(kit_join("{\"lines\":[", kit_object(kit_join(kit_repeat("n", 53), "\xd0\xb6\xd0\xb6"), "1")), "]}");
    CHECK_EQ_STR(test, line_answer(json, "lines[12]."),
                 kit_join(kit_join("unknown argument: lines[12].", kit_repeat("n", 53)), "."));
}

static void t_a_prefix_longer_than_the_joined_limit_is_cut(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"x\":1}");
    const char *prefix = kit_repeat("p", 200);
    CHECK(test, !args_known_in(reader, reader->root, &books_line_keys, core_str_from_cstr(prefix)));
    CHECK_EQ_STR(test, args_kit_text(), kit_join(kit_join("unknown argument: ", kit_repeat("p", 64)), "."));
}

static void t_known_in_a_value_that_is_not_an_object_passes(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"lines\":[1,[\"x\"],\"y\",null]}");
    const json_value_t *lines = args_value(reader, "lines");
    for (size_t index = 0; index < json_len(lines); index++) {
        CHECK(test, args_known_in(reader, json_at(lines, index), &books_line_keys, core_str_from_cstr("lines[0].")));
    }
    CHECK(test, args_known_in(reader, NULL, &books_line_keys, core_str_from_cstr("")));
    CHECK(test, !args_failing(reader));
}

static void t_shifts_unknown_key_with_the_list_of_its_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"from\":\"2026-12-01\"}", &shifts_list_keys),
                 "unknown argument from; the arguments are event_id, date, from_date, to_date, person, offset");
    CHECK_EQ_STR(test, kit_unknown("{\"x\":1}", &shifts_positions_keys),
                 "unknown argument x; the tool takes no arguments");
    CHECK_EQ_STR(test, kit_unknown("{\"person\":1}", &shifts_mine_keys),
                 "unknown argument person; the arguments are offset");
    CHECK_EQ_STR(test, kit_unknown("{\"pay\":1}", &shifts_set_position_keys),
                 "unknown argument pay; the arguments are id, name, pay_cents");
    CHECK_EQ_STR(test, kit_unknown("{\"a\\nb\":1}", &shifts_list_keys),
                 "unknown argument a?b; the arguments are event_id, date, from_date, to_date, person, offset");
}

static void t_shifts_cuts_a_long_key_without_a_mark(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("\xd0\xb6", 40), "1"), &shifts_mine_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("\xd0\xb6", 32)), "; the arguments are offset"));
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &shifts_mine_keys), "unknown argument ; the arguments are offset");
}

CTEST_SUITE("args_echo_nested",
            {"books_unknown_key_of_a_line_carries_its_prefix", t_books_unknown_key_of_a_line_carries_its_prefix},
            {"books_prefix_and_key_are_cut_together", t_books_prefix_and_key_are_cut_together},
            {"a_prefix_longer_than_the_joined_limit_is_cut", t_a_prefix_longer_than_the_joined_limit_is_cut},
            {"known_in_a_value_that_is_not_an_object_passes", t_known_in_a_value_that_is_not_an_object_passes},
            {"shifts_unknown_key_with_the_list_of_its_action", t_shifts_unknown_key_with_the_list_of_its_action},
            {"shifts_cuts_a_long_key_without_a_mark", t_shifts_cuts_a_long_key_without_a_mark})
