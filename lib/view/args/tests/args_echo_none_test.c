#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const people_list_names[] = {"include_removed"};
static const char *const people_add_names[] = {"name", "email"};
static const char *const people_update_names[] = {"person", "name", "email"};
static const char *const people_remove_names[] = {"person"};
static const char *const calendar_upcoming_names[] = {"limit", "brand"};
static const char *const calendar_find_names[] = {"date", "from_date", "to_date", "brand", "series_id", "offset"};
static const char *const pos_product_names[] = {"product_id"};
static const char *const pos_list_names[] = {"category", "search", "include_retired", "offset"};

static const args_keys people_list_keys = {.names = people_list_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                           .before = "unknown argument; the argument is include_removed",
                                           .after = ""};
static const args_keys people_add_keys = {.names = people_add_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                          .before = "unknown argument; the arguments are name and email",
                                          .after = ""};
static const args_keys people_update_keys = {.names = people_update_names, .count = 3, .echo = ARGS_ECHO_NONE,
                                             .before = "unknown argument; the arguments are person, name and email",
                                             .after = ""};
static const args_keys people_remove_keys = {.names = people_remove_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                             .before = "unknown argument; the argument is person", .after = ""};
static const args_keys calendar_upcoming_keys = {.names = calendar_upcoming_names, .count = 2,
                                                 .echo = ARGS_ECHO_NONE,
                                                 .before = "unknown argument; the arguments are limit and brand",
                                                 .after = ""};
static const args_keys calendar_find_keys = {
    .names = calendar_find_names, .count = 6, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset",
    .after = ""};
static const args_keys calendar_series_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE,
                                               .before = "list_series takes no arguments", .after = ""};
static const args_keys pos_product_keys = {.names = pos_product_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                           .before = "unknown argument; the arguments are product_id", .after = ""};
static const args_keys pos_list_keys = {
    .names = pos_list_names, .count = 4, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are category, search, include_retired and offset", .after = ""};
static const args_keys pos_categories_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE,
                                              .before = "unknown argument; this tool takes no arguments",
                                              .after = ""};

static void t_people_unknown_key_answers_the_constant_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"include_removed\":1,\"all\":true}", &people_list_keys),
                 "unknown argument; the argument is include_removed");
    CHECK_EQ_STR(test, kit_unknown("{\"name\":1,\"phone\":\"1\"}", &people_add_keys),
                 "unknown argument; the arguments are name and email");
    CHECK_EQ_STR(test, kit_unknown("{\"person\":0,\"id\":1}", &people_update_keys),
                 "unknown argument; the arguments are person, name and email");
    CHECK_EQ_STR(test, kit_unknown("{\"person\":1,\"name\":\"Ana Example\"}", &people_remove_keys),
                 "unknown argument; the argument is person");
}

static void t_calendar_unknown_key_answers_the_constant_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"limits\":5}", &calendar_upcoming_keys),
                 "unknown argument; the arguments are limit and brand");
    CHECK_EQ_STR(test, kit_unknown("{\"limit\":5,\"Brand\":\"Party Hall\"}", &calendar_upcoming_keys),
                 "unknown argument; the arguments are limit and brand");
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"2026-12-05\",\"night\":1}", &calendar_find_keys),
                 "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset");
    CHECK_EQ_STR(test, kit_unknown("{\"limit\":1}", &calendar_series_keys), "list_series takes no arguments");
}

static void t_pos_unknown_key_answers_the_constant_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"id\":17}", &pos_product_keys), "unknown argument; the arguments are product_id");
    CHECK_EQ_STR(test, kit_unknown("{\"query\":\"x\"}", &pos_list_keys),
                 "unknown argument; the arguments are category, search, include_retired and offset");
    CHECK_EQ_STR(test, kit_unknown("{\"category\":\"5\"}", &pos_categories_keys),
                 "unknown argument; this tool takes no arguments");
}

static void t_none_never_shows_the_key_whatever_its_bytes(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &people_remove_keys), "unknown argument; the argument is person");
    CHECK_EQ_STR(test, kit_unknown("{\"a\\u0001b\\u007f\":1}", &people_remove_keys),
                 "unknown argument; the argument is person");
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("\xd0\xb6", 90), "1"), &people_remove_keys),
                 "unknown argument; the argument is person");
    CHECK_EQ_STR(test, kit_unknown("{\"person\":null,\"x\":null}", &people_remove_keys),
                 "unknown argument; the argument is person");
}

static void t_known_keys_pass_and_write_nothing(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"person\":2,\"name\":\"Ana Example\",\"email\":\"\"}");
    CHECK(test, reader != NULL);
    CHECK(test, args_known(reader, &people_update_keys));
    CHECK(test, !args_failing(reader));
    CHECK_EQ_STR(test, args_kit_text(), "");
    reader = args_kit_open("{}");
    CHECK(test, args_known(reader, &calendar_series_keys));
    CHECK_EQ_STR(test, args_kit_text(), "");
}

CTEST_SUITE("args_echo_none",
            {"people_unknown_key_answers_the_constant_of_each_action",
             t_people_unknown_key_answers_the_constant_of_each_action},
            {"calendar_unknown_key_answers_the_constant_of_each_action",
             t_calendar_unknown_key_answers_the_constant_of_each_action},
            {"pos_unknown_key_answers_the_constant_of_each_action",
             t_pos_unknown_key_answers_the_constant_of_each_action},
            {"none_never_shows_the_key_whatever_its_bytes", t_none_never_shows_the_key_whatever_its_bytes},
            {"known_keys_pass_and_write_nothing", t_known_keys_pass_and_write_nothing})
