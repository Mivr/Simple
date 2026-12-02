#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const list_names[] = {"event_id", "date", "include_cancelled", "offset"};
static const char *const get_names[] = {"reservation_id"};
static const char *const book_names[] = {"event_id", "date",  "table", "party_size", "arrival",
                                         "guest_name", "phone", "email", "notes",      "language"};

static const args_keys list_keys = {.names = list_names, .count = 4, .echo = ARGS_ECHO_SPACE_DASH,
                                    .before = "unknown argument ", .after = ""};
static const args_keys get_keys = {.names = get_names, .count = 1, .echo = ARGS_ECHO_SPACE_DASH,
                                   .before = "unknown argument ", .after = ""};
static const args_keys book_keys = {.names = book_names, .count = 10, .echo = ARGS_ECHO_SPACE_DASH,
                                    .before = "unknown argument ", .after = ""};

static void t_reservations_unknown_key_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"2026-12-05\",\"colour\":1}", &list_keys), "unknown argument colour");
    CHECK_EQ_STR(test, kit_unknown("{\"reservation_id\":\"x\",\"guest\":1}", &get_keys), "unknown argument guest");
    CHECK_EQ_STR(test, kit_unknown("{\"date\":\"2026-12-05\",\"table\":\"T1\",\"seats\":2}", &book_keys),
                 "unknown argument seats");
}

static void t_reservations_shows_control_bytes_as_spaces(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"a\\tb\":1}", &list_keys), "unknown argument a b");
    CHECK_EQ_STR(test, kit_unknown("{\"\\u0000\\u001fx\":1}", &list_keys), "unknown argument   x");
}

static void t_reservations_keeps_the_delete_byte(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"a\\u007f\":1}", &get_keys), "unknown argument a\x7f");
}

static void t_reservations_shows_an_empty_key_as_a_dash(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &get_keys), "unknown argument -");
}

static void t_reservations_cuts_a_long_key_on_a_character_and_marks_it(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("\xd0\xb6", 40), "1"), &get_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("\xd0\xb6", 32)), "..."));
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("r", 64), "1"), &get_keys),
                 kit_join("unknown argument ", kit_repeat("r", 64)));
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("r", 65), "1"), &get_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("r", 64)), "..."));
}

CTEST_SUITE("args_echo_space_dash",
            {"reservations_unknown_key_of_each_action", t_reservations_unknown_key_of_each_action},
            {"reservations_shows_control_bytes_as_spaces", t_reservations_shows_control_bytes_as_spaces},
            {"reservations_keeps_the_delete_byte", t_reservations_keeps_the_delete_byte},
            {"reservations_shows_an_empty_key_as_a_dash", t_reservations_shows_an_empty_key_as_a_dash},
            {"reservations_cuts_a_long_key_on_a_character_and_marks_it",
             t_reservations_cuts_a_long_key_on_a_character_and_marks_it})
