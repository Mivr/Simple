#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

core_str_t pfx_s(const char *c);
const ev_t *pfx_remove(uint32_t person);
unsigned pfx_run(people_slice_t *s, const ev_t *command);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);
bool pfx_is(core_str_t value, const char *expected);

static people_slice_t g_s;
static char g_long[80];

static void start(void) {
    memset(&g_s, 0, sizeof g_s);
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    (void)pfx_person(&g_s, "Old Example", "old@example.com");
    (void)pfx_person(&g_s, "Иван Пример", "");
    (void)pfx_run(&g_s, pfx_remove(2));
}

static void t_by_email_ignores_removed_people(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("old@example.com")), 0);
    CHECK_EQ_U64(t, pfx_person(&g_s, "Old Again", "old@example.com"), 4);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("old@example.com")), 4);
}

static void t_by_email_finds_in_other_case(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ANA@EXAMPLE.COM")), 1);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ana@example.com")), 1);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ana@example.org")), 0);
}

static void t_by_email_returns_0_for_empty_null_and_65_bytes(ctest_t *t) {
    core_str_t long_email = {g_long, 65};
    start();
    memset(g_long, 'a', sizeof g_long);
    g_long[1] = '@';
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("")), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, (core_str_t){NULL, 0}), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, (core_str_t){NULL, 15}), 0);
    CHECK_EQ_U64(t, people_by_email(NULL, pfx_s("ana@example.com")), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, long_email), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("ana@example.com\n")), 0);
}

static void t_by_email_does_not_find_a_person_without_email(ctest_t *t) {
    start();
    CHECK(t, people_active(&g_s, 3));
    CHECK_EQ_U64(t, people_email(&g_s, 3).len, 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, pfx_s("")), 0);
    CHECK_EQ_U64(t, people_by_email(&g_s, (core_str_t){g_s.person[2].email, 0}), 0);
}

static void t_exists_and_active_for_0_removed_and_unknown(ctest_t *t) {
    start();
    CHECK(t, !people_exists(&g_s, 0));
    CHECK(t, !people_active(&g_s, 0));
    CHECK(t, people_exists(&g_s, 1));
    CHECK(t, people_active(&g_s, 1));
    CHECK(t, people_exists(&g_s, 2));
    CHECK(t, !people_active(&g_s, 2));
    CHECK(t, !people_exists(&g_s, 4));
    CHECK(t, !people_active(&g_s, 4));
    CHECK(t, !people_exists(NULL, 1));
    CHECK(t, !people_active(NULL, 1));
}

static void t_name_and_email_for_0_removed_and_unknown(ctest_t *t) {
    start();
    CHECK(t, pfx_is(people_name(&g_s, 2), "Old Example"));
    CHECK(t, pfx_is(people_email(&g_s, 2), "old@example.com"));
    CHECK(t, pfx_is(people_name(&g_s, 3), "Иван Пример"));
    CHECK_EQ_U64(t, people_email(&g_s, 3).len, 0);
    CHECK_EQ_U64(t, people_name(&g_s, 0).len, 0);
    CHECK_EQ_U64(t, people_email(&g_s, 0).len, 0);
    CHECK_EQ_U64(t, people_name(&g_s, 4).len, 0);
    CHECK_EQ_U64(t, people_email(&g_s, 4).len, 0);
    CHECK_EQ_U64(t, people_name(NULL, 1).len, 0);
    CHECK_EQ_U64(t, people_email(NULL, 1).len, 0);
}

static void t_name_is_a_view_into_the_slice(ctest_t *t) {
    start();
    CHECK(t, people_name(&g_s, 1).ptr == g_s.person[0].name);
    CHECK(t, people_email(&g_s, 1).ptr == g_s.person[0].email);
}

static void t_a_full_64_byte_name_has_no_terminator(ctest_t *t) {
    char name[65];
    memset(name, 'n', 64);
    name[64] = 0;
    memset(&g_s, 0, sizeof g_s);
    CHECK_EQ_U64(t, pfx_person(&g_s, name, ""), 1);
    CHECK_EQ_U64(t, people_name(&g_s, 1).len, 64);
    CHECK(t, memcmp(people_name(&g_s, 1).ptr, name, 64) == 0);
}

static void t_count_and_iteration_in_id_order(ctest_t *t) {
    static const char *const names[] = {"Ana Example", "Old Example", "Иван Пример"};
    uint32_t id;
    start();
    CHECK_EQ_U64(t, people_count(&g_s), 3);
    CHECK_EQ_U64(t, people_count(NULL), 0);
    for (id = 1; id <= people_count(&g_s); id++) CHECK(t, pfx_is(people_name(&g_s, id), names[id - 1u]));
    memset(&g_s, 0, sizeof g_s);
    CHECK_EQ_U64(t, people_count(&g_s), 0);
}

CTEST_SUITE("people_select",
    {"by_email_ignores_removed_people", t_by_email_ignores_removed_people},
    {"by_email_finds_in_other_case", t_by_email_finds_in_other_case},
    {"by_email_returns_0_for_empty_null_and_65_bytes", t_by_email_returns_0_for_empty_null_and_65_bytes},
    {"by_email_does_not_find_a_person_without_email", t_by_email_does_not_find_a_person_without_email},
    {"exists_and_active_for_0_removed_and_unknown", t_exists_and_active_for_0_removed_and_unknown},
    {"name_and_email_for_0_removed_and_unknown", t_name_and_email_for_0_removed_and_unknown},
    {"name_is_a_view_into_the_slice", t_name_is_a_view_into_the_slice},
    {"a_full_64_byte_name_has_no_terminator", t_a_full_64_byte_name_has_no_terminator},
    {"count_and_iteration_in_id_order", t_count_and_iteration_in_id_order})
