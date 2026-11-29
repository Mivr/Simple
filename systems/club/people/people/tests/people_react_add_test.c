#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

const ev_t *pfx_ev(uint16_t type, const void *payload, size_t n);
people_add_t pfx_add_payload(const char *name, const char *email);
const ev_t *pfx_add(const char *name, const char *email);
const ev_t *pfx_remove(uint32_t person);
unsigned pfx_react(const people_slice_t *s, const ev_t *command, ev_t *out, uint8_t cap);
unsigned pfx_run(people_slice_t *s, const ev_t *command);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);
people_rejected_t pfx_rejected(const ev_t *e);
uint8_t pfx_reason(const people_slice_t *s, const ev_t *command);
people_text_t pfx_text_of(const ev_t *e);
void pfx_fill(people_slice_t *s, uint32_t n);

static people_slice_t g_s;
static ev_t g_out[4];

static void start(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
}

static uint8_t reason_of_payload(const people_add_t *a) {
    return pfx_reason(&g_s, pfx_ev(PEOPLE_ADD, a, sizeof *a));
}

static void t_add_with_name_and_email_emits_added_then_email_set(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "ana@example.com");
    start();
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[0]).person, 1);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "Ana Example");
    CHECK_EQ_U64(t, g_out[1].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[1]).person, 1);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[1]).text, "ana@example.com");
}

static void t_add_without_name_derives_the_local_part(ctest_t *t) {
    ev_t command = *pfx_add("", "mira.example@example.com");
    start();
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 2);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "mira.example");
    CHECK_EQ_STR(t, pfx_text_of(&g_out[1]).text, "mira.example@example.com");
}

static void t_add_with_name_only_emits_added_alone(ctest_t *t) {
    ev_t command = *pfx_add("Иван Пример", "");
    start();
    (void)pfx_person(&g_s, "Ana Example", "");
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[0]).person, 2);
    CHECK_EQ_STR(t, pfx_text_of(&g_out[0]).text, "Иван Пример");
}

static void t_facts_copy_corr_and_mono_ms(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "ana@example.com");
    command.h.corr = 77;
    command.h.mono_ms = 123456;
    command.h.seq = 9;
    start();
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 2);
    CHECK_EQ_U64(t, g_out[0].h.corr, 77);
    CHECK_EQ_U64(t, g_out[1].h.corr, 77);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, 123456);
    CHECK_EQ_U64(t, g_out[1].h.mono_ms, 123456);
    CHECK_EQ_U64(t, g_out[0].h.seq, 0);
    CHECK_EQ_U64(t, g_out[0].h.ver, PEOPLE_TYPE_VERSION);
}

static void t_add_bad_command_for_reserved_bytes(ctest_t *t) {
    people_add_t a = pfx_add_payload("Ana Example", "");
    start();
    a.reserved[0] = 1;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
    a.reserved[0] = 0;
    a.reserved[1] = 0x80;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
}

static void t_add_bad_command_for_lengths_out_of_range(ctest_t *t) {
    people_add_t a = pfx_add_payload("", "");
    start();
    memset(a.text, 'a', sizeof a.text);
    a.name_len = 65;
    a.email_len = 3;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
    a.name_len = 3;
    a.email_len = 65;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
    a.name_len = 5;
    a.email_len = 64;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
}

static void t_add_bad_command_for_bytes_after_the_packed_text(ctest_t *t) {
    people_add_t a = pfx_add_payload("Ana Example", "ana@example.com");
    start();
    a.text[67] = 'x';
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
    a.text[67] = 0;
    a.text[a.name_len + a.email_len] = 'x';
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
}

static void t_add_bad_name_for_no_name_and_no_email(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("", "")), PEOPLE_REJECT_BAD_NAME);
}

static void t_add_bad_name_for_a_name_that_breaks_the_rule(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add(" Ana", "")), PEOPLE_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana\x01", "ana@example.com")), PEOPLE_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana\xC0\x80", "")), PEOPLE_REJECT_BAD_NAME);
}

static void t_add_bad_email_for_an_email_that_breaks_the_rule(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana Example", "ana.example.com")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("", "ana @example.com")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("", "@example.com")), PEOPLE_REJECT_BAD_EMAIL);
}

static void t_add_email_taken_carries_the_holder_in_any_case(ctest_t *t) {
    ev_t command = *pfx_add("Ana Twin", "ANA@Example.COM");
    people_rejected_t r;
    start();
    (void)pfx_person(&g_s, "Mira Example", "mira@example.com");
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_EMAIL_TAKEN);
    CHECK_EQ_U64(t, r.holder, 2);
    CHECK_EQ_U64(t, r.person, 0);
    CHECK_EQ_U64(t, r.command, PEOPLE_ADD);
    CHECK_EQ_U64(t, r.reserved, 0);
}

static void t_add_with_the_email_of_a_removed_person_is_accepted(ctest_t *t) {
    ev_t command = *pfx_add("Ana Again", "ana@example.com");
    start();
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    CHECK_EQ_U64(t, pfx_run(&g_s, pfx_remove(1)), 1);
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, pfx_text_of(&g_out[0]).person, 2);
}

static void t_add_full_when_every_id_is_given(ctest_t *t) {
    people_rejected_t r;
    ev_t command = *pfx_add("Late Example", "");
    start();
    pfx_fill(&g_s, PEOPLE_CAP);
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_FULL);
    CHECK_EQ_U64(t, r.holder, 0);
}

static void t_add_reports_the_first_broken_rule(ctest_t *t) {
    people_add_t a = pfx_add_payload(" Ana", "bad");
    start();
    (void)pfx_person(&g_s, "Ana Example", "ana@example.com");
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add(" Ana", "bad")), PEOPLE_REJECT_BAD_NAME);
    a.reserved[0] = 1;
    CHECK_EQ_U64(t, reason_of_payload(&a), PEOPLE_REJECT_BAD_COMMAND);
    pfx_fill(&g_s, PEOPLE_CAP);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana", "bad")), PEOPLE_REJECT_BAD_EMAIL);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana", "ana@example.com")), PEOPLE_REJECT_EMAIL_TAKEN);
    CHECK_EQ_U64(t, pfx_reason(&g_s, pfx_add("Ana", "new@example.com")), PEOPLE_REJECT_FULL);
}

static void t_add_with_a_wrong_version_is_bad_command(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "ana@example.com");
    people_rejected_t r;
    start();
    command.h.ver = PEOPLE_TYPE_VERSION + 1;
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 1);
    r = pfx_rejected(&g_out[0]);
    CHECK_EQ_U64(t, r.reason, PEOPLE_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, r.person, 0);
    CHECK_EQ_U64(t, r.command, PEOPLE_ADD);
}

static void t_add_into_a_buffer_of_one_reports_overflow(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "ana@example.com");
    start();
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 1), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, g_out[1].h.type, 0);
}

static void t_null_arguments_and_other_types_give_nothing(ctest_t *t) {
    ev_t command = *pfx_add("Ana Example", "");
    ev_t fact = *pfx_ev(PEOPLE_REMOVED, &(people_ref_t){1, 0}, sizeof(people_ref_t));
    const void *none[1] = {NULL};
    const void *slices[1] = {&g_s};
    rx_emit_t out = {g_out, 0, 2};
    start();
    people_react(NULL, &command, &out);
    people_react(none, &command, &out);
    people_react(slices, NULL, &out);
    people_react(slices, &command, NULL);
    CHECK_EQ_U64(t, out.n, 0);
    CHECK_EQ_U64(t, pfx_react(&g_s, &fact, g_out, 2), 0);
    command.h.type = CLUB_TICK;
    CHECK_EQ_U64(t, pfx_react(&g_s, &command, g_out, 2), 0);
}

CTEST_SUITE("people_react_add",
    {"add_with_name_and_email_emits_added_then_email_set", t_add_with_name_and_email_emits_added_then_email_set},
    {"add_without_name_derives_the_local_part", t_add_without_name_derives_the_local_part},
    {"add_with_name_only_emits_added_alone", t_add_with_name_only_emits_added_alone},
    {"facts_copy_corr_and_mono_ms", t_facts_copy_corr_and_mono_ms},
    {"add_bad_command_for_reserved_bytes", t_add_bad_command_for_reserved_bytes},
    {"add_bad_command_for_lengths_out_of_range", t_add_bad_command_for_lengths_out_of_range},
    {"add_bad_command_for_bytes_after_the_packed_text", t_add_bad_command_for_bytes_after_the_packed_text},
    {"add_bad_name_for_no_name_and_no_email", t_add_bad_name_for_no_name_and_no_email},
    {"add_bad_name_for_a_name_that_breaks_the_rule", t_add_bad_name_for_a_name_that_breaks_the_rule},
    {"add_bad_email_for_an_email_that_breaks_the_rule", t_add_bad_email_for_an_email_that_breaks_the_rule},
    {"add_email_taken_carries_the_holder_in_any_case", t_add_email_taken_carries_the_holder_in_any_case},
    {"add_with_the_email_of_a_removed_person_is_accepted", t_add_with_the_email_of_a_removed_person_is_accepted},
    {"add_full_when_every_id_is_given", t_add_full_when_every_id_is_given},
    {"add_reports_the_first_broken_rule", t_add_reports_the_first_broken_rule},
    {"add_with_a_wrong_version_is_bad_command", t_add_with_a_wrong_version_is_bad_command},
    {"add_into_a_buffer_of_one_reports_overflow", t_add_into_a_buffer_of_one_reports_overflow},
    {"null_arguments_and_other_types_give_nothing", t_null_arguments_and_other_types_give_nothing})
