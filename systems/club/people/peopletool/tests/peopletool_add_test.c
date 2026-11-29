#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static void call_add(ctest_t *t, const char *args, bool error) {
    bool is_error = !error;
    CHECK(t, ptfx_call(PTFX_ADD, args, &is_error));
    CHECK(t, is_error == error);
}

static void expect_call(ctest_t *t, const char *args, bool error, const char *expected) {
    call_add(t, args, error);
    CHECK_EQ_STR(t, ptfx_text(), expected);
}

static void t_adds_a_person_with_an_email(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_call(t, "{\"name\":\"Mira Example\",\"email\":\"mira@example.com\"}", false,
                "Added.\nperson 1: Mira Example; email mira@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 2);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_ADDED, 1, "Mira Example"));
    CHECK(t, ptfx_fact_is_text(1, PEOPLE_EMAIL_SET, 1, "mira@example.com"));
}

static void t_adds_a_person_without_an_email(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_call(t, "{\"name\":\"Иван Пример\"}", false, "Added.\nperson 1: Иван Пример; no email; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_ADDED, 1, "Иван Пример"));
}

static void t_an_empty_email_means_none(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_call(t, "{\"name\":\"Ana Example\",\"email\":\"  \"}", false,
                "Added.\nperson 1: Ana Example; no email; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
}

static void t_name_and_email_are_trimmed(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_call(t, "{\"name\":\" \\tAna Example\\n\",\"email\":\" ana@example.com \"}", false,
                "Added.\nperson 1: Ana Example; email ana@example.com; active\n");
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_ADDED, 1, "Ana Example"));
    CHECK(t, ptfx_fact_is_text(1, PEOPLE_EMAIL_SET, 1, "ana@example.com"));
}

static void t_the_new_id_follows_the_highest_given(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    CHECK(t, ptfx_seed_removed("Old Example", "old@example.com"));
    ptfx_forget_facts();
    expect_call(t, "{\"name\":\"Mira Example\",\"email\":\"mira@example.com\"}", false,
                "Added.\nperson 3: Mira Example; email mira@example.com; active\n");
}

static void t_a_name_equal_to_the_local_part_needs_one_command(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_call(t, "{\"name\":\"mira\",\"email\":\"mira@example.com\"}", false,
                "Added.\nperson 1: mira; email mira@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 2);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_ADDED, 1, "mira"));
}

static const char long_name[] = "Aleksandra Konstantinova Example Long";
static const char long_email[] = "aleksandra.konstantinova@example.com";

static void t_name_and_email_that_do_not_fit_one_command_take_two(ctest_t *t) {
    static char args[256];
    static char expected[256];
    CHECK(t, sizeof long_name - 1u + sizeof long_email - 1u > PEOPLE_ADD_TEXT_BYTES);
    CHECK(t, ptfx_open());
    snprintf(args, sizeof args, "{\"name\":\"%s\",\"email\":\"%s\"}", long_name, long_email);
    snprintf(expected, sizeof expected, "Added.\nperson 1: %s; email %s; active\n", long_name, long_email);
    expect_call(t, args, false, expected);
    CHECK_EQ_U64(t, ptfx_n_facts(), 3);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_ADDED, 1, "aleksandra.konstantinova"));
    CHECK(t, ptfx_fact_is_text(1, PEOPLE_EMAIL_SET, 1, long_email));
    CHECK(t, ptfx_fact_is_text(2, PEOPLE_NAMED, 1, long_name));
}

static void t_the_longest_name_and_email_are_added_in_two_commands(ctest_t *t) {
    char name[PEOPLE_NAME_BYTES + 1];
    char email[PEOPLE_EMAIL_BYTES + 1];
    char args[256];
    memset(name, 'N', PEOPLE_NAME_BYTES);
    name[PEOPLE_NAME_BYTES] = 0;
    memset(email, 'e', PEOPLE_EMAIL_BYTES);
    email[PEOPLE_EMAIL_BYTES - 12] = '@';
    email[PEOPLE_EMAIL_BYTES] = 0;
    CHECK(t, ptfx_open());
    snprintf(args, sizeof args, "{\"name\":\"%s\",\"email\":\"%s\"}", name, email);
    call_add(t, args, false);
    CHECK(t, strncmp(ptfx_text(), "Added.\nperson 1: NNNN", 21) == 0);
    CHECK_EQ_U64(t, ptfx_n_facts(), 3);
    CHECK(t, ptfx_fact_is_text(2, PEOPLE_NAMED, 1, name));
}

static void t_two_command_add_refused_for_a_taken_email_adds_nothing(ctest_t *t) {
    static char args[256];
    static char expected[512];
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", long_email), 1);
    ptfx_forget_facts();
    snprintf(args, sizeof args, "{\"name\":\"%s\",\"email\":\"%s\"}", long_name, long_email);
    snprintf(expected, sizeof expected,
             "Refused: the email %s already belongs to person 1.\nperson 1: Ana Example; email %s; active\n",
             long_email, long_email);
    expect_call(t, args, true, expected);
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_EMAIL_TAKEN, 0, 1));
}

static void t_a_taken_email_is_refused_and_names_the_holder(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    ptfx_forget_facts();
    expect_call(t, "{\"name\":\"Other Example\",\"email\":\"ANA@example.com\"}", true,
                "Refused: the email ANA@example.com already belongs to person 1.\n"
                "person 1: Ana Example; email ana@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_EMAIL_TAKEN, 0, 1));
    CHECK_EQ_U64(t, people_count(ptfx_slice()), 1);
}

static void t_the_email_of_a_removed_person_can_be_given_again(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK(t, ptfx_seed_removed("Old Example", "old@example.com"));
    ptfx_forget_facts();
    expect_call(t, "{\"name\":\"New Example\",\"email\":\"old@example.com\"}", false,
                "Added.\nperson 2: New Example; email old@example.com; active\n");
}

static void t_a_full_list_refuses_the_next_person(ctest_t *t) {
    char name[16];
    unsigned number;
    bool seeded = ptfx_open();
    for (number = 1; number <= PEOPLE_CAP; number++) {
        snprintf(name, sizeof name, "P%u", number);
        seeded = seeded && ptfx_seed(name, "") == number;
    }
    CHECK(t, seeded);
    ptfx_forget_facts();
    expect_call(t, "{\"name\":\"Late Example\"}", true,
                "Refused: the list of people is full (128 people, removed ones included).\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_FULL, 0, 0));
}

static void t_the_last_free_id_is_given(ctest_t *t) {
    char name[16];
    unsigned number;
    bool seeded = ptfx_open();
    for (number = 1; number < PEOPLE_CAP; number++) {
        snprintf(name, sizeof name, "P%u", number);
        seeded = seeded && ptfx_seed(name, "") == number;
    }
    CHECK(t, seeded);
    expect_call(t, "{\"name\":\"Last Example\"}", false, "Added.\nperson 128: Last Example; no email; active\n");
}

CTEST_SUITE("peopletool_add",
    {"adds_a_person_with_an_email", t_adds_a_person_with_an_email},
    {"adds_a_person_without_an_email", t_adds_a_person_without_an_email},
    {"an_empty_email_means_none", t_an_empty_email_means_none},
    {"name_and_email_are_trimmed", t_name_and_email_are_trimmed},
    {"the_new_id_follows_the_highest_given", t_the_new_id_follows_the_highest_given},
    {"a_name_equal_to_the_local_part_needs_one_command", t_a_name_equal_to_the_local_part_needs_one_command},
    {"name_and_email_that_do_not_fit_one_command_take_two", t_name_and_email_that_do_not_fit_one_command_take_two},
    {"the_longest_name_and_email_are_added_in_two_commands", t_the_longest_name_and_email_are_added_in_two_commands},
    {"two_command_add_refused_for_a_taken_email_adds_nothing",
     t_two_command_add_refused_for_a_taken_email_adds_nothing},
    {"a_taken_email_is_refused_and_names_the_holder", t_a_taken_email_is_refused_and_names_the_holder},
    {"the_email_of_a_removed_person_can_be_given_again", t_the_email_of_a_removed_person_can_be_given_again},
    {"a_full_list_refuses_the_next_person", t_a_full_list_refuses_the_next_person},
    {"the_last_free_id_is_given", t_the_last_free_id_is_given})
