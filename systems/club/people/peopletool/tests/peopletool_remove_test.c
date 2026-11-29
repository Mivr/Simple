#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static void seed(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    CHECK_EQ_U64(t, ptfx_seed("Old Example", "old@example.com"), 2);
    ptfx_forget_facts();
}

static void expect_call(ctest_t *t, const char *args, bool error, const char *expected) {
    bool is_error = !error;
    CHECK(t, ptfx_call(PTFX_REMOVE, args, &is_error));
    CHECK(t, is_error == error);
    CHECK_EQ_STR(t, ptfx_text(), expected);
}

static void t_removes_an_active_person(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":2}", false, "Removed.\nperson 2: Old Example; email old@example.com; removed\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_ref(0, PEOPLE_REMOVED, 2));
    CHECK(t, !people_active(ptfx_slice(), 2));
}

static void t_removing_twice_says_already_removed(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":2}", false, "Removed.\nperson 2: Old Example; email old@example.com; removed\n");
    ptfx_forget_facts();
    expect_call(t, "{\"person\":2}", false,
                "Already removed.\nperson 2: Old Example; email old@example.com; removed\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 0);
}

static void t_an_unknown_person_is_refused(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":3}", true, "Refused: there is no person 3.\n");
    CHECK_EQ_U64(t, ptfx_n_facts(), 1);
    CHECK(t, ptfx_fact_is_rejected(0, PEOPLE_REJECT_NO_PERSON, 3, 0));
}

static void t_a_removed_person_no_longer_owns_the_email(ctest_t *t) {
    seed(t);
    expect_call(t, "{\"person\":1}", false, "Removed.\nperson 1: Ana Example; email ana@example.com; removed\n");
    CHECK_EQ_U64(t, people_by_email(ptfx_slice(), core_str_from_cstr("ana@example.com")), 0);
}

CTEST_SUITE("peopletool_remove",
    {"removes_an_active_person", t_removes_an_active_person},
    {"removing_twice_says_already_removed", t_removing_twice_says_already_removed},
    {"an_unknown_person_is_refused", t_an_unknown_person_is_refused},
    {"a_removed_person_no_longer_owns_the_email", t_a_removed_person_no_longer_owns_the_email})
