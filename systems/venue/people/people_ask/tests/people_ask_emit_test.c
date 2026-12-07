#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

static const char long_name[] = "Aleksandra Konstantinova Example Long";
static const char long_email[] = "aleksandra.konstantinova@example.com";

static void t_adds_a_person_with_an_email(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added("{\"name\":\"Mira Example\",\"email\":\"mira@example.com\"}", "Mira Example",
                                "mira@example.com"));
    CHECK(test, ask_bench_added("{\"email\":\"mira@example.com\",\"name\":\"Mira Example\"}", "Mira Example",
                                "mira@example.com"));
}

static void t_adds_a_person_without_an_email(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added("{\"name\":\"Иван Пример\"}", "Иван Пример", ""));
}

static void t_an_empty_email_means_none(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added("{\"name\":\"Ana Example\",\"email\":\"  \"}", "Ana Example", ""));
    CHECK(test, ask_bench_added("{\"name\":\"Ana Example\",\"email\":\"\"}", "Ana Example", ""));
}

static void t_name_and_email_are_trimmed(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added("{\"name\":\" \\tAna Example\\n\",\"email\":\" ana@example.com \"}", "Ana Example",
                                "ana@example.com"));
    CHECK(test, ask_bench_added("{\"name\":\"\\u000bAna\\r\\f\",\"email\":\"\\tana@example.com\\r\\n\"}", "Ana",
                                "ana@example.com"));
}

static void t_a_name_equal_to_the_local_part_needs_one_command(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added("{\"name\":\"mira\",\"email\":\"mira@example.com\"}", "mira", "mira@example.com"));
}

static void t_name_and_email_that_do_not_fit_one_command_take_two(ctest_t *test) {
    static char arguments[256];
    CHECK(test, people_ask_bench_open());
    CHECK(test, strlen(long_name) + strlen(long_email) > 68u);
    snprintf(arguments, sizeof arguments, "{\"name\":\"%s\",\"email\":\"%s\"}", long_name, long_email);
    CHECK(test, ask_bench_added(arguments, long_name, long_email));
}

static void t_the_longest_name_and_email_are_added_in_two_commands(ctest_t *test) {
    static char arguments[256];
    char name[PEOPLE_NAME_MAX + 1] = {0};
    char email[PEOPLE_EMAIL_MAX + 1] = {0};
    memset(name, 'N', PEOPLE_NAME_MAX);
    memset(email, 'e', PEOPLE_EMAIL_MAX);
    email[PEOPLE_EMAIL_MAX - 12] = '@';
    snprintf(arguments, sizeof arguments, "{\"name\":\" %s \",\"email\":\"\\t%s\"}", name, email);
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_added(arguments, name, email));
}

static void t_sets_an_email(ctest_t *test) {
    people_update fields = {.person = 3, .email_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":3,\"email\":\"ivan@example.com\"}", &fields, "", "ivan@example.com"));
}

static void t_renames(ctest_t *test) {
    people_update fields = {.person = 1, .name_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":1,\"name\":\" Ana Renamed \"}", &fields, "Ana Renamed", ""));
}

static void t_an_empty_email_clears_it(ctest_t *test) {
    people_update fields = {.person = 1, .email_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":1,\"email\":\"\"}", &fields, "", ""));
    CHECK(test, ask_bench_updated("{\"person\":1,\"email\":\" \\t\"}", &fields, "", ""));
}

static void t_changes_both_email_first(ctest_t *test) {
    people_update fields = {.person = 1, .name_given = 1, .email_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":1,\"name\":\"Ana Other\",\"email\":\"other@example.com\"}", &fields,
                                  "Ana Other", "other@example.com"));
    CHECK(test, ask_bench_updated("{\"email\":\"other@example.com\",\"name\":\"Ana Other\",\"person\":1}", &fields,
                                  "Ana Other", "other@example.com"));
}

static void t_a_change_of_letter_case_is_an_update(ctest_t *test) {
    people_update fields = {.person = 1, .email_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":1,\"email\":\"Ana@Example.com\"}", &fields, "", "Ana@Example.com"));
}

static void t_the_largest_person_id_is_refused_as_unknown(ctest_t *test) {
    people_update fields = {.person = UINT32_MAX, .email_given = 1};
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_updated("{\"person\":4294967295,\"email\":\"\"}", &fields, "", ""));
    CHECK(test, ask_bench_removed("{\"person\":4294967295}", UINT32_MAX));
}

static void t_removes_an_active_person(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_removed("{\"person\":2}", 2));
    CHECK(test, ask_bench_removed("{\"person\":1}", 1));
    CHECK(test, ask_bench_removed(" { \"person\" : 128 } ", 128));
}

static void t_empty_arguments_object_is_the_default(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_read("{}", 0));
}

static void t_include_removed_false_hides_removed_people(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_read("{\"include_removed\":false}", 0));
}

static void t_include_removed_shows_everyone_in_id_order(ctest_t *test) {
    CHECK(test, people_ask_bench_open());
    CHECK(test, ask_bench_read("{\"include_removed\":true}", 1));
}

CTEST_SUITE("people_ask_emit",
    {"adds_a_person_with_an_email", t_adds_a_person_with_an_email},
    {"adds_a_person_without_an_email", t_adds_a_person_without_an_email},
    {"an_empty_email_means_none", t_an_empty_email_means_none},
    {"name_and_email_are_trimmed", t_name_and_email_are_trimmed},
    {"a_name_equal_to_the_local_part_needs_one_command", t_a_name_equal_to_the_local_part_needs_one_command},
    {"name_and_email_that_do_not_fit_one_command_take_two", t_name_and_email_that_do_not_fit_one_command_take_two},
    {"the_longest_name_and_email_are_added_in_two_commands", t_the_longest_name_and_email_are_added_in_two_commands},
    {"sets_an_email", t_sets_an_email},
    {"renames", t_renames},
    {"an_empty_email_clears_it", t_an_empty_email_clears_it},
    {"changes_both_email_first", t_changes_both_email_first},
    {"a_change_of_letter_case_is_an_update", t_a_change_of_letter_case_is_an_update},
    {"the_largest_person_id_is_refused_as_unknown", t_the_largest_person_id_is_refused_as_unknown},
    {"removes_an_active_person", t_removes_an_active_person},
    {"empty_arguments_object_is_the_default", t_empty_arguments_object_is_the_default},
    {"include_removed_false_hides_removed_people", t_include_removed_false_hides_removed_people},
    {"include_removed_shows_everyone_in_id_order", t_include_removed_shows_everyone_in_id_order})
