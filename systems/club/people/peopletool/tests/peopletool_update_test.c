#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static void seed(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    CHECK(t, ptfx_seed_removed("Old Example", "old@example.com"));
    CHECK_EQ_U64(t, ptfx_seed("Иван Пример", ""), 3);
    ptfx_forget_facts();
}

static void expect_call(ctest_t *t, const char *args, bool error, const char *expected) {
    bool is_error = !error;
    CHECK(t, ptfx_call(PTFX_UPDATE, args, &is_error));
    CHECK(t, is_error == error);
    CHECK_EQ_STR(t, ptfx_text(), expected);
}

static void t_sets_an_email(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":3,\"email\":\"ivan@example.com\"}", false,
                "Updated.\nperson 3: Иван Пример; email ivan@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_EMAIL_SET, 3, "ivan@example.com"));
}

static void t_renames(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"name\":\" Ana Renamed \"}", false,
                "Updated.\nperson 1: Ana Renamed; email ana@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_NAMED, 1, "Ana Renamed"));
}

static void t_an_empty_email_clears_it(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"email\":\"\"}", false, "Updated.\nperson 1: Ana Example; no email; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_EMAIL_SET, 1, ""));
}

static void t_changes_both_email_first(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"name\":\"Ana Other\",\"email\":\"other@example.com\"}", false,
                "Updated.\nperson 1: Ana Other; email other@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 2);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_EMAIL_SET, 1, "other@example.com"));
    CHECK(t, ptfx_fact_is_text(1, PEOPLE_NAMED, 1, "Ana Other"));
}

static void t_the_same_values_are_no_change(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"name\":\"Ana Example\",\"email\":\"ana@example.com\"}", false,
                "No change.\nperson 1: Ana Example; email ana@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 0);
}

static void t_a_new_email_with_the_same_name_is_an_update(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"name\":\"Ana Example\",\"email\":\"ana2@example.com\"}", false,
                "Updated.\nperson 1: Ana Example; email ana2@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
}

static void t_the_same_email_with_a_new_name_is_an_update(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"name\":\"Ana New\",\"email\":\"ana@example.com\"}", false,
                "Updated.\nperson 1: Ana New; email ana@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_text(0, PEOPLE_NAMED, 1, "Ana New"));
}

static void t_a_change_of_letter_case_is_an_update(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1,\"email\":\"Ana@Example.com\"}", false,
                "Updated.\nperson 1: Ana Example; email Ana@Example.com; active\n");
}

static void t_an_unknown_person_is_refused(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":9,\"name\":\"Nobody Example\"}", true, "Refused: there is no person 9.\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_NO_PERSON, 9, 0));
}

static void t_the_largest_person_id_is_refused_as_unknown(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":4294967295,\"email\":\"\"}", true, "Refused: there is no person 4294967295.\n");
}

static void t_a_removed_person_is_refused_with_its_line(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":2,\"name\":\"New Name\"}", true,
                "Refused: person 2 is removed and cannot be changed.\n"
                "person 2: Old Example; email old@example.com; removed\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_REMOVED, 2, 0));
}

static void t_a_taken_email_is_refused_and_names_the_holder(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":3,\"email\":\"ana@EXAMPLE.com\"}", true,
                "Refused: the email ana@EXAMPLE.com already belongs to person 1.\n"
                "person 1: Ana Example; email ana@example.com; active\n");
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_EMAIL_TAKEN, 3, 1));
}

static void t_a_refused_email_stops_before_the_rename(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":3,\"name\":\"Ivan Renamed\",\"email\":\"ana@example.com\"}", true,
                "Refused: the email ana@example.com already belongs to person 1.\n"
                "person 1: Ana Example; email ana@example.com; active\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_EMAIL_TAKEN, 3, 1));
    CHECK(t, memcmp(people_name(ptfx_slice(), 3).ptr, "Иван Пример", strlen("Иван Пример")) == 0);
}

static void t_the_email_of_a_removed_person_can_be_taken(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":3,\"email\":\"old@example.com\"}", false,
                "Updated.\nperson 3: Иван Пример; email old@example.com; active\n");
}

CTEST_SUITE("peopletool_update",
    {"sets_an_email", t_sets_an_email},
    {"renames", t_renames},
    {"an_empty_email_clears_it", t_an_empty_email_clears_it},
    {"changes_both_email_first", t_changes_both_email_first},
    {"the_same_values_are_no_change", t_the_same_values_are_no_change},
    {"a_new_email_with_the_same_name_is_an_update", t_a_new_email_with_the_same_name_is_an_update},
    {"the_same_email_with_a_new_name_is_an_update", t_the_same_email_with_a_new_name_is_an_update},
    {"a_change_of_letter_case_is_an_update", t_a_change_of_letter_case_is_an_update},
    {"an_unknown_person_is_refused", t_an_unknown_person_is_refused},
    {"the_largest_person_id_is_refused_as_unknown", t_the_largest_person_id_is_refused_as_unknown},
    {"a_removed_person_is_refused_with_its_line", t_a_removed_person_is_refused_with_its_line},
    {"a_taken_email_is_refused_and_names_the_holder", t_a_taken_email_is_refused_and_names_the_holder},
    {"a_refused_email_stops_before_the_rename", t_a_refused_email_stops_before_the_rename},
    {"the_email_of_a_removed_person_can_be_taken", t_the_email_of_a_removed_person_can_be_taken})
