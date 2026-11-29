#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

const ev_t *pfx_ev(uint16_t type, const void *payload, size_t n);
people_text_t pfx_text(uint32_t person, const char *text);
const ev_t *pfx_rename(uint32_t person, const char *name);
const ev_t *pfx_set_email(uint32_t person, const char *email);
const ev_t *pfx_remove(uint32_t person);
unsigned pfx_react(const people_slice_t *s, const ev_t *command, ev_t *out, uint8_t cap);
unsigned pfx_run(people_slice_t *s, const ev_t *command);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);
people_rejected_t pfx_rejected(const ev_t *e);
uint8_t pfx_reason(const people_slice_t *s, const ev_t *command);
people_text_t pfx_text_of(const ev_t *e);

static people_slice_t g_s;
static ev_t g_out[2];

static void start(void) {
    memset(&g_s, 0, sizeof g_s);
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    (void)pfx_person(&g_s, "Old Example", "old@example.com");
    (void)pfx_person(&g_s, "Иван Пример", "");
    (void)pfx_run(&g_s, pfx_remove(2));
}

static unsigned react(const ev_t *command) {
    memset(g_out, 0, sizeof g_out);
    return pfx_react(&g_s, command, g_out, 2);
}

static const ev_t *with_reserved(uint16_t type, uint32_t person, const char *text) {
    people_text_t p = pfx_text(person, text);
    p.reserved[3] = 1;
    return pfx_ev(type, &p, sizeof p);
}

static const ev_t *with_byte_after_nul(uint16_t type, uint32_t person, const char *text) {
    people_text_t p = pfx_text(person, text);
    p.text[63] = 'x';
    return pfx_ev(type, &p, sizeof p);
}

static void t_rename_emits_named(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_rename(3, "Иван Новак")), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_NAMED);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[0]).person, 3);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "Иван Новак");
}

static void t_rename_with_the_stored_bytes_emits_nothing(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_rename(1, "Ana Example")), 0);
    CHECK_EQ_U64(t, react(pfx_rename(1, "ana example")), 1);
}

static void t_rename_rejections_in_order(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, with_reserved(PEOPLE_RENAME, 0, "")), PEOPLE_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(0, "")), PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(4, "Ana Example")), PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(2, "")), PEOPLE_REJECT_REMOVED);
    CHECK_EQ_U64(t, pfx_reason(&g_s, with_byte_after_nul(PEOPLE_RENAME, 1, "Ana")), PEOPLE_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(1, "")), PEOPLE_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(1, "Ana ")), PEOPLE_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_rename(1, "Ana\x7F")), PEOPLE_REJECT_BAD_NAME);
}

static void t_rejection_names_the_command_and_its_person(ctest_t *t) {
    people_rejected_t r;
    start();
    CHECK_EQ_U64(t, react(pfx_rename(2, "New Example")), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.person, 2);
    CHECK_EQ_U64(t, r.holder, 0);
    CHECK_EQ_U64(t, r.command, PEOPLE_RENAME);
    CHECK_EQ_U64(t, react(pfx_remove(9)), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.person, 9);
    CHECK_EQ_U64(t, r.command, PEOPLE_REMOVE);
    CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_NO_PERSON);
}

static void t_set_email_emits_email_set_and_clears(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_set_email(3, "ivan@example.com")), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "ivan@example.com");
    CHECK_EQ_U64(t, react(pfx_set_email(1, "")), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[0]).text[0], 0);
}

static void t_set_email_with_the_stored_bytes_emits_nothing(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_set_email(1, "ana@example.com")), 0);
    CHECK_EQ_U64(t, react(pfx_set_email(3, "")), 0);
}

static void t_set_email_to_own_email_in_other_case_emits(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_set_email(1, "Ana@Example.com")), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "Ana@Example.com");
}

static void t_set_email_to_the_email_of_a_removed_person_is_accepted(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_set_email(3, "OLD@example.com")), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_EMAIL_SET);
}

static void t_set_email_taken_carries_the_holder(ctest_t *t) {
    people_rejected_t r;
    start();
    CHECK_EQ_U64(t, react(pfx_set_email(3, "ANA@example.com")), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_EMAIL_TAKEN);
    CHECK_EQ_U64(t, r.holder, 1);
    CHECK_EQ_U64(t, r.person, 3);
    CHECK_EQ_U64(t, r.command, PEOPLE_SET_EMAIL);
}

static void t_set_email_rejections_in_order(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, with_reserved(PEOPLE_SET_EMAIL, 0, "bad")), PEOPLE_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(0, "bad")), PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(4, "new@example.com")), PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(2, "bad")), PEOPLE_REJECT_REMOVED);
    CHECK_EQ_U64(t, pfx_reason(&g_s, with_byte_after_nul(PEOPLE_SET_EMAIL, 3, "")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(3, "no-at-sign")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(3, "a@b@example.com")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_set_email(3, "ana@example.com")), PEOPLE_REJECT_EMAIL_TAKEN);
}

static void t_remove_emits_removed(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_remove(3)), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_REMOVED);
    CHECK_EQ_U64(t, g_out[0].p.b[0], 3);
}

static void t_remove_of_a_removed_person_emits_nothing(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, react(pfx_remove(2)), 0);
}

static void t_remove_rejections_in_order(ctest_t *t) {
    people_ref_t r = {0, 1};
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_ev(PEOPLE_REMOVE, &r, sizeof r)), PEOPLE_REJECT_BAD_COMMAND);
    r.person = 1;
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_ev(PEOPLE_REMOVE, &r, sizeof r)), PEOPLE_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_remove(0)), PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_remove(4)), PEOPLE_REJECT_NO_PERSON);
}

static void t_a_wrong_version_is_bad_command_with_person_0(ctest_t *t) {
    ev_t commands[3];
    size_t i;
    start();
    commands[0] = *pfx_rename(1, "New Example");
    commands[1] = *pfx_set_email(1, "new@example.com");
    commands[2] = *pfx_remove(1);
    for (i = 0; i < 3; i++) {
        people_rejected_t r;
        commands[i].h.ver = 0;
        CHECK_EQ_U64(t, react(&commands[i]), 1);
        r = pfx_rejected(&g_out[0]);
        CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_BAD_COMMAND);
        CHECK_EQ_U64(t, r.person, 0);
        CHECK_EQ_U64(t, r.command, commands[i].h.type);
    }
}

CTEST_SUITE("people_react_change",
    {"rename_emits_named", t_rename_emits_named},
    {"rename_with_the_stored_bytes_emits_nothing", t_rename_with_the_stored_bytes_emits_nothing},
    {"rename_rejections_in_order", t_rename_rejections_in_order},
    {"rejection_names_the_command_and_its_person", t_rejection_names_the_command_and_its_person},
    {"set_email_emits_email_set_and_clears", t_set_email_emits_email_set_and_clears},
    {"set_email_with_the_stored_bytes_emits_nothing", t_set_email_with_the_stored_bytes_emits_nothing},
    {"set_email_to_own_email_in_other_case_emits", t_set_email_to_own_email_in_other_case_emits},
    {"set_email_to_the_email_of_a_removed_person_is_accepted",
     t_set_email_to_the_email_of_a_removed_person_is_accepted},
    {"set_email_taken_carries_the_holder", t_set_email_taken_carries_the_holder},
    {"set_email_rejections_in_order", t_set_email_rejections_in_order},
    {"remove_emits_removed", t_remove_emits_removed},
    {"remove_of_a_removed_person_emits_nothing", t_remove_of_a_removed_person_emits_nothing},
    {"remove_rejections_in_order", t_remove_rejections_in_order},
    {"a_wrong_version_is_bad_command_with_person_0", t_a_wrong_version_is_bad_command_with_person_0})
