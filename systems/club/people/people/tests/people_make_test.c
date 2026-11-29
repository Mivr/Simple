#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

core_str_t pfx_s(const char *c);
unsigned pfx_react(const people_slice_t *s, const ev_t *command, ev_t *out, uint8_t cap);
people_text_t pfx_text_of(const ev_t *e);

static ev_t g_cmd, g_untouched;
static char g_a[80], g_b[80];

static core_str_t run_of(char *buf, char c, size_t n) {
    memset(buf, c, n);
    return (core_str_t){buf, n};
}

static people_add_t add_of(const ev_t *e) {
    people_add_t a;
    memset(&a, 0xFF, sizeof a);
    if (!ev_get(e, people_type(PEOPLE_ADD), &a, sizeof a)) memset(&a, 0xFF, sizeof a);
    return a;
}

static void spoil(void) {
    memset(&g_cmd, 0xAB, sizeof g_cmd);
    g_untouched = g_cmd;
}

static bool untouched(void) {
    return memcmp(&g_cmd, &g_untouched, sizeof g_cmd) == 0;
}

static void t_make_add_packs_name_then_email(ctest_t *t) {
    people_add_t a;
    spoil();
    CHECK(t, people_make_add(&g_cmd, pfx_s("ana@example.com"), pfx_s("Ana Example")));
    CHECK_EQ_U64(t, g_cmd.h.type, PEOPLE_ADD);
    CHECK_EQ_U64(t, g_cmd.h.ver, PEOPLE_TYPE_VERSION);
    CHECK_EQ_U64(t, g_cmd.h.flags, 0);
    CHECK_EQ_U64(t, g_cmd.h.corr, 0);
    CHECK_EQ_U64(t, g_cmd.h.seq, 0);
    CHECK_EQ_U64(t, g_cmd.h.mono_ms, 0);
    a = add_of(&g_cmd);
    CHECK_EQ_U64(t, a.name_len, 11);
    CHECK_EQ_U64(t, a.email_len, 15);
    CHECK_EQ_U64(t, a.reserved[0] | a.reserved[1], 0);
    CHECK(t, memcmp(a.text, "Ana Exampleana@example.com", 26) == 0);
    CHECK_EQ_U64(t, a.text[26] | a.text[67], 0);
}

static void t_make_add_stores_the_local_part_as_no_name(ctest_t *t) {
    CHECK(t, people_make_add(&g_cmd, pfx_s("mira@example.com"), pfx_s("mira")));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, 0);
    CHECK_EQ_U64(t, add_of(&g_cmd).email_len, 16);
    CHECK(t, people_make_add(&g_cmd, pfx_s("mira@example.com"), pfx_s("")));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, 0);
    CHECK(t, people_make_add(&g_cmd, pfx_s("mira@example.com"), pfx_s("Mira")));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, 4);
}

static void t_make_add_accepts_a_64_byte_email_with_its_local_part(ctest_t *t) {
    core_str_t email = run_of(g_a, 'm', 64);
    g_a[52] = '@';
    CHECK(t, people_make_add(&g_cmd, email, (core_str_t){g_a, 52}));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, 0);
    CHECK_EQ_U64(t, add_of(&g_cmd).email_len, 64);
}

static void t_make_add_with_only_a_name(ctest_t *t) {
    CHECK(t, people_make_add(&g_cmd, pfx_s(""), pfx_s("Иван Пример")));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, strlen("Иван Пример"));
    CHECK_EQ_U64(t, add_of(&g_cmd).email_len, 0);
    CHECK(t, people_make_add(&g_cmd, (core_str_t){NULL, 0}, run_of(g_b, 'n', 64)));
}

static void t_make_add_refuses_both_empty(ctest_t *t) {
    spoil();
    CHECK(t, !people_make_add(&g_cmd, pfx_s(""), pfx_s("")));
    CHECK(t, !people_make_add(&g_cmd, (core_str_t){NULL, 0}, (core_str_t){NULL, 0}));
    CHECK(t, untouched());
}

static void t_make_add_refuses_65_byte_values(ctest_t *t) {
    spoil();
    CHECK(t, !people_make_add(&g_cmd, run_of(g_a, 'e', 65), pfx_s("")));
    CHECK(t, !people_make_add(&g_cmd, pfx_s(""), run_of(g_b, 'n', 65)));
    CHECK(t, untouched());
}

static void t_make_add_refuses_a_40_byte_name_with_a_40_byte_email(ctest_t *t) {
    core_str_t email = run_of(g_a, 'e', 40);
    spoil();
    g_a[10] = '@';
    CHECK(t, !people_make_add(&g_cmd, email, run_of(g_b, 'n', 40)));
    CHECK(t, untouched());
    CHECK(t, people_make_add(&g_cmd, email, run_of(g_b, 'n', 28)));
    CHECK(t, !people_make_add(&g_cmd, email, run_of(g_b, 'n', 29)));
}

static void t_make_add_refuses_null_command_and_null_text(ctest_t *t) {
    spoil();
    CHECK(t, !people_make_add(NULL, pfx_s("ana@example.com"), pfx_s("Ana")));
    CHECK(t, !people_make_add(&g_cmd, (core_str_t){NULL, 3}, pfx_s("Ana")));
    CHECK(t, !people_make_add(&g_cmd, pfx_s("ana@example.com"), (core_str_t){NULL, 3}));
    CHECK(t, untouched());
}

static void t_make_add_does_not_validate_content(ctest_t *t) {
    CHECK(t, people_make_add(&g_cmd, pfx_s("not an email"), pfx_s(" \x01")));
    CHECK_EQ_U64(t, add_of(&g_cmd).name_len, 2);
    CHECK_EQ_U64(t, add_of(&g_cmd).email_len, 12);
}

static void t_make_rename_limits(ctest_t *t) {
    CHECK(t, people_make_rename(&g_cmd, 7, run_of(g_a, 'n', 64)));
    CHECK_EQ_U64(t, g_cmd.h.type, PEOPLE_RENAME);
    CHECK_EQ_U64(t, pfx_text_of(&g_cmd).person, 7);
    CHECK(t, memcmp(pfx_text_of(&g_cmd).text, g_a, 64) == 0);
    CHECK(t, people_make_rename(&g_cmd, 7, pfx_s("")));
    CHECK_EQ_U64(t, pfx_text_of(&g_cmd).text[0], 0);
    spoil();
    CHECK(t, !people_make_rename(&g_cmd, 7, run_of(g_a, 'n', 65)));
    CHECK(t, !people_make_rename(&g_cmd, 7, (core_str_t){NULL, 1}));
    CHECK(t, !people_make_rename(NULL, 7, pfx_s("Ana")));
    CHECK(t, untouched());
}

static void t_make_set_email_limits(ctest_t *t) {
    CHECK(t, people_make_set_email(&g_cmd, 3, pfx_s("ivan@example.com")));
    CHECK_EQ_U64(t, g_cmd.h.type, PEOPLE_SET_EMAIL);
    CHECK_EQ_U64(t, pfx_text_of(&g_cmd).person, 3);
    CHECK_EQ_STR(t, pfx_text_of(&g_cmd).text, "ivan@example.com");
    CHECK(t, people_make_set_email(&g_cmd, 3, (core_str_t){NULL, 0}));
    CHECK_EQ_U64(t, pfx_text_of(&g_cmd).text[0], 0);
    spoil();
    CHECK(t, !people_make_set_email(&g_cmd, 3, run_of(g_a, 'e', 65)));
    CHECK(t, !people_make_set_email(&g_cmd, 3, (core_str_t){NULL, 2}));
    CHECK(t, !people_make_set_email(NULL, 3, pfx_s("")));
    CHECK(t, untouched());
}

static void t_make_remove_refuses_only_a_null_command(ctest_t *t) {
    people_ref_t r = {9, 9};
    CHECK(t, people_make_remove(&g_cmd, 0));
    CHECK(t, people_make_remove(&g_cmd, UINT32_MAX));
    CHECK_EQ_U64(t, g_cmd.h.type, PEOPLE_REMOVE);
    CHECK(t, ev_get(&g_cmd, people_type(PEOPLE_REMOVE), &r, sizeof r));
    CHECK_EQ_U64(t, r.person, UINT32_MAX);
    CHECK_EQ_U64(t, r.reserved, 0);
    CHECK(t, !people_make_remove(NULL, 1));
}

static void t_built_commands_are_accepted_by_the_reactor(ctest_t *t) {
    static people_slice_t s;
    ev_t out[2];
    memset(&s, 0, sizeof s);
    CHECK(t, people_make_add(&g_cmd, pfx_s("mira@example.com"), pfx_s("mira")));
    CHECK_EQ_U64(t, pfx_react(&s, &g_cmd, out, 2), 2);
    CHECK_EQ_U64(t, out[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_STR(t, pfx_text_of(&out[0]).text, "mira");
    CHECK_EQ_U64(t, out[1].h.type, PEOPLE_EMAIL_SET);
}

CTEST_SUITE("people_make",
    {"make_add_packs_name_then_email", t_make_add_packs_name_then_email},
    {"make_add_stores_the_local_part_as_no_name", t_make_add_stores_the_local_part_as_no_name},
    {"make_add_accepts_a_64_byte_email_with_its_local_part", t_make_add_accepts_a_64_byte_email_with_its_local_part},
    {"make_add_with_only_a_name", t_make_add_with_only_a_name},
    {"make_add_refuses_both_empty", t_make_add_refuses_both_empty},
    {"make_add_refuses_65_byte_values", t_make_add_refuses_65_byte_values},
    {"make_add_refuses_a_40_byte_name_with_a_40_byte_email", t_make_add_refuses_a_40_byte_name_with_a_40_byte_email},
    {"make_add_refuses_null_command_and_null_text", t_make_add_refuses_null_command_and_null_text},
    {"make_add_does_not_validate_content", t_make_add_does_not_validate_content},
    {"make_rename_limits", t_make_rename_limits},
    {"make_set_email_limits", t_make_set_email_limits},
    {"make_remove_refuses_only_a_null_command", t_make_remove_refuses_only_a_null_command},
    {"built_commands_are_accepted_by_the_reactor", t_built_commands_are_accepted_by_the_reactor})
