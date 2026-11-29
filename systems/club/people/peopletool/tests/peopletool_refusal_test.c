#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static const uint16_t g_commands[] = {PEOPLE_ADD, PEOPLE_RENAME, PEOPLE_SET_EMAIL, PEOPLE_REMOVE};
static const uint16_t g_emits[] = {PEOPLE_REJECTED};
static const uint8_t g_reads[] = {CLUB_SLICE_PEOPLE};

static uint8_t g_reason;
static bool g_silent;

static void scripted_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    people_rejected_t rejected;
    (void)slices;
    if (g_silent || out->n >= out->cap) return;
    memset(&rejected, 0, sizeof rejected);
    if (e->h.type != PEOPLE_ADD) memcpy(&rejected.person, e->p.b, sizeof rejected.person);
    rejected.command = e->h.type;
    rejected.reason = g_reason;
    if (ev_put(&out->ev[out->n], people_type(PEOPLE_REJECTED), &rejected, sizeof rejected)) out->n++;
}

static const club_reactor_t g_scripted_reactor = {
    scripted_react, g_commands, 4, g_reads, 1, g_emits, 1, 1, CLUB_RANK_DOMAIN, "scripted_react",
};

static club_module_t scripted_module(void) {
    club_module_t m = people_module;
    m.name = "scripted_people";
    m.reactors = &g_scripted_reactor;
    m.n_reactors = 1;
    return m;
}

static void open_scripted(ctest_t *t, uint8_t reason, bool silent) {
    static club_module_t module;
    module = scripted_module();
    g_reason = reason;
    g_silent = silent;
    CHECK(t, ptfx_open_module(&module));
}

static void expect_call(ctest_t *t, ptfx_tool_t tool, const char *args, bool error, const char *expected) {
    bool is_error = !error;
    CHECK(t, ptfx_call(tool, args, &is_error));
    CHECK(t, is_error == error);
    CHECK_EQ_STR(t, ptfx_text(), expected);
}

static void t_a_bad_name_refusal_is_said_in_plain_words(ctest_t *t) {
    open_scripted(t, PEOPLE_REJECT_BAD_NAME, false);
    expect_call(t, PTFX_ADD, "{\"name\":\"Mira Example\"}", true, "Refused: the name is not valid.\n");
    expect_call(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"Mira\"}", true, "Refused: the name is not valid.\n");
}

static void t_a_bad_email_refusal_is_said_in_plain_words(ctest_t *t) {
    open_scripted(t, PEOPLE_REJECT_BAD_EMAIL, false);
    expect_call(t, PTFX_ADD, "{\"name\":\"Mira\",\"email\":\"mira@example.com\"}", true,
                "Refused: the email is not valid.\n");
    expect_call(t, PTFX_UPDATE, "{\"person\":1,\"email\":\"mira@example.com\"}", true,
                "Refused: the email is not valid.\n");
}

static void t_a_bad_command_refusal_is_not_understood(ctest_t *t) {
    open_scripted(t, PEOPLE_REJECT_BAD_COMMAND, false);
    expect_call(t, PTFX_REMOVE, "{\"person\":1}", true, "Refused: the change was not understood.\n");
    expect_call(t, PTFX_ADD, "{\"name\":\"Mira\"}", true, "Refused: the change was not understood.\n");
}

static void t_an_unknown_reason_is_not_understood(ctest_t *t) {
    open_scripted(t, 0, false);
    expect_call(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"Mira\"}", true, "Refused: the change was not understood.\n");
    open_scripted(t, 200, false);
    expect_call(t, PTFX_REMOVE, "{\"person\":1}", true, "Refused: the change was not understood.\n");
}

static void t_a_full_refusal_states_the_capacity(ctest_t *t) {
    open_scripted(t, PEOPLE_REJECT_FULL, false);
    expect_call(t, PTFX_ADD, "{\"name\":\"Mira\"}", true,
                "Refused: the list of people is full (128 people, removed ones included).\n");
}

static void t_a_refusal_for_an_unknown_person_has_no_person_line(ctest_t *t) {
    open_scripted(t, PEOPLE_REJECT_REMOVED, false);
    expect_call(t, PTFX_REMOVE, "{\"person\":5}", true, "Refused: person 5 is removed and cannot be changed.\n");
    open_scripted(t, PEOPLE_REJECT_EMAIL_TAKEN, false);
    expect_call(t, PTFX_UPDATE, "{\"person\":5,\"email\":\"mira@example.com\"}", true,
                "Refused: the email mira@example.com already belongs to person 0.\n");
}

static void t_an_add_answered_without_facts_is_not_recorded(ctest_t *t) {
    open_scripted(t, 0, true);
    expect_call(t, PTFX_ADD, "{\"name\":\"Mira\"}", true, "the change could not be recorded");
}

static void t_a_change_answered_without_facts_is_no_change(ctest_t *t) {
    open_scripted(t, 0, true);
    expect_call(t, PTFX_UPDATE, "{\"person\":1,\"name\":\"Mira\",\"email\":\"\"}", false, "No change.\n");
    expect_call(t, PTFX_REMOVE, "{\"person\":1}", false, "Already removed.\n");
}

CTEST_SUITE("peopletool_refusal",
    {"a_bad_name_refusal_is_said_in_plain_words", t_a_bad_name_refusal_is_said_in_plain_words},
    {"a_bad_email_refusal_is_said_in_plain_words", t_a_bad_email_refusal_is_said_in_plain_words},
    {"a_bad_command_refusal_is_not_understood", t_a_bad_command_refusal_is_not_understood},
    {"an_unknown_reason_is_not_understood", t_an_unknown_reason_is_not_understood},
    {"a_full_refusal_states_the_capacity", t_a_full_refusal_states_the_capacity},
    {"a_refusal_for_an_unknown_person_has_no_person_line", t_a_refusal_for_an_unknown_person_has_no_person_line},
    {"an_add_answered_without_facts_is_not_recorded", t_an_add_answered_without_facts_is_not_recorded},
    {"a_change_answered_without_facts_is_no_change", t_a_change_answered_without_facts_is_no_change})
