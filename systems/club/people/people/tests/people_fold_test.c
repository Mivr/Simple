#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

const ev_t *pfx_ev(uint16_t type, const void *payload, size_t n);
const ev_t *pfx_fact(uint16_t type, uint32_t person, const char *text);
const ev_t *pfx_add(const char *name, const char *email);
void pfx_fill(people_slice_t *s, uint32_t n);
bool pfx_is(core_str_t value, const char *expected);

static people_slice_t g_s, g_before, g_expected;

static void fold(uint16_t type, uint32_t person, const char *text) {
    people_fold(&g_s, pfx_fact(type, person, text));
}

static void start_with_two(void) {
    memset(&g_s, 0, sizeof g_s);
    fold(PEOPLE_ADDED, 1, "Ana Example");
    fold(PEOPLE_EMAIL_SET, 1, "ana@example.com");
    fold(PEOPLE_ADDED, 2, "Old Example");
    g_before = g_s;
}

static bool only_counted(void) {
    g_expected = g_before;
    g_expected.n_rejected++;
    return memcmp(&g_expected, &g_s, sizeof g_s) == 0;
}

static bool unchanged(void) {
    return memcmp(&g_before, &g_s, sizeof g_s) == 0;
}

static void t_added_creates_the_record_and_raises_n_people(ctest_t *t) {
    const people_person_t *p = &g_s.person[0];
    memset(&g_s, 0, sizeof g_s);
    fold(PEOPLE_ADDED, 1, "Ana Example");
    CHECK_EQ_U64(t, g_s.n_people, 1);
    CHECK_EQ_U64(t, p->id, 1);
    CHECK_EQ_U64(t, p->active, 1);
    CHECK_EQ_STR(t, p->name, "Ana Example");
    CHECK_EQ_U64(t, p->email[0], 0);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
    fold(PEOPLE_ADDED, 2, "Mira Example");
    CHECK_EQ_U64(t, g_s.n_people, 2);
    CHECK_EQ_U64(t, g_s.person[1].id, 2);
}

static void t_added_out_of_order_is_counted_and_changes_nothing_else(ctest_t *t) {
    start_with_two();
    fold(PEOPLE_ADDED, 4, "Skip Example");
    CHECK(t, only_counted());
    start_with_two();
    fold(PEOPLE_ADDED, 0, "Zero Example");
    CHECK(t, only_counted());
}

static void t_added_for_129_is_counted(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    pfx_fill(&g_s, PEOPLE_CAP);
    CHECK_EQ_U64(t, g_s.n_people, 128);
    g_before = g_s;
    fold(PEOPLE_ADDED, 129, "Late Example");
    CHECK(t, only_counted());
    CHECK_EQ_U64(t, g_s.n_people, 128);
}

static void t_added_again_keeps_the_email(ctest_t *t) {
    start_with_two();
    fold(PEOPLE_ADDED, 1, "Ana Again");
    CHECK_EQ_STR(t, g_s.person[0].name, "Ana Again");
    CHECK(t, pfx_is(people_email(&g_s, 1), "ana@example.com"));
    CHECK_EQ_U64(t, g_s.n_people, 2);
}

static void t_named_changes_only_the_name(ctest_t *t) {
    start_with_two();
    fold(PEOPLE_NAMED, 2, "New Example");
    memcpy(g_before.person[1].name, g_s.person[1].name, PEOPLE_NAME_BYTES);
    CHECK(t, unchanged());
    CHECK_EQ_STR(t, g_s.person[1].name, "New Example");
}

static void t_email_set_sets_and_clears_only_the_email(ctest_t *t) {
    start_with_two();
    fold(PEOPLE_EMAIL_SET, 2, "old@example.com");
    CHECK(t, pfx_is(people_email(&g_s, 2), "old@example.com"));
    fold(PEOPLE_EMAIL_SET, 1, "");
    CHECK_EQ_U64(t, people_email(&g_s, 1).len, 0);
    fold(PEOPLE_EMAIL_SET, 2, "");
    CHECK(t, unchanged() == false);
    memset(g_before.person[0].email, 0, PEOPLE_EMAIL_BYTES);
    CHECK(t, unchanged());
}

static void t_removed_clears_only_active(ctest_t *t) {
    start_with_two();
    fold(PEOPLE_REMOVED, 1, "");
    CHECK_EQ_U64(t, g_s.person[0].active, 0);
    g_before.person[0].active = 0;
    CHECK(t, unchanged());
}

static void t_facts_for_an_unknown_id_are_counted(ctest_t *t) {
    static const uint16_t types[] = {PEOPLE_NAMED, PEOPLE_EMAIL_SET, PEOPLE_REMOVED};
    static const uint32_t ids[] = {0, 3, 129, UINT32_MAX};
    size_t i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            start_with_two();
            fold(types[i], ids[j], "ghost@example.com");
            CHECK(t, only_counted());
        }
    }
}

static void t_rejected_is_counted_and_saturates(ctest_t *t) {
    people_rejected_t r = {0, 0, PEOPLE_ADD, PEOPLE_REJECT_FULL, 0};
    const ev_t *e;
    start_with_two();
    e = pfx_ev(PEOPLE_REJECTED, &r, sizeof r);
    people_fold(&g_s, e);
    CHECK(t, only_counted());
    g_s.n_rejected = UINT32_MAX - 1u;
    people_fold(&g_s, e);
    CHECK_EQ_U64(t, g_s.n_rejected, UINT32_MAX);
    people_fold(&g_s, e);
    CHECK_EQ_U64(t, g_s.n_rejected, UINT32_MAX);
}

static void t_other_types_wrong_version_and_null_change_nothing(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "");
    ev_t wrong = *pfx_fact(PEOPLE_ADDED, 3, "New Example");
    ev_t tick;
    memset(&tick, 0, sizeof tick);
    tick.h.type = CLUB_TICK;
    wrong.h.ver = PEOPLE_TYPE_VERSION + 1;
    start_with_two();
    people_fold(&g_s, &command);
    people_fold(&g_s, &tick);
    people_fold(&g_s, &wrong);
    people_fold(&g_s, NULL);
    people_fold(NULL, &wrong);
    wrong.h.type = PEOPLE_REJECTED;
    people_fold(&g_s, &wrong);
    CHECK(t, unchanged());
}

CTEST_SUITE("people_fold",
    {"added_creates_the_record_and_raises_n_people", t_added_creates_the_record_and_raises_n_people},
    {"added_out_of_order_is_counted_and_changes_nothing_else",
     t_added_out_of_order_is_counted_and_changes_nothing_else},
    {"added_for_129_is_counted", t_added_for_129_is_counted},
    {"added_again_keeps_the_email", t_added_again_keeps_the_email},
    {"named_changes_only_the_name", t_named_changes_only_the_name},
    {"email_set_sets_and_clears_only_the_email", t_email_set_sets_and_clears_only_the_email},
    {"removed_clears_only_active", t_removed_clears_only_active},
    {"facts_for_an_unknown_id_are_counted", t_facts_for_an_unknown_id_are_counted},
    {"rejected_is_counted_and_saturates", t_rejected_is_counted_and_saturates},
    {"other_types_wrong_version_and_null_change_nothing", t_other_types_wrong_version_and_null_change_nothing})
