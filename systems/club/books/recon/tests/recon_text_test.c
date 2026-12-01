#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static rcfx_world_t g_world;

static const char k_long_note[] =
    "Deposit returned by the sound hire company for the summer terrace, paid back after the last open air night "
    "of the season; their receipt is in the drawer";

static bool with_note(uint8_t length) {
    recon_member_t line = rcfx_member(0, RECON_LINE, 1, 4000);
    recon_member_t refund = rcfx_reason(1, RECON_REASON_REFUND, -4000);
    refund.note_len = length;
    return rcfx_setup(&g_world) && rcfx_line(&g_world, RCFX_MAIN, "2026-10-12", 4000) == 1 &&
           rcfx_add(&g_world, &line) == RCFX_ACCEPTED && rcfx_add(&g_world, &refund) == RCFX_ACCEPTED;
}

static uint8_t text_refusal(const textparts_part_t *part) {
    return rcfx_put_part(&g_world, part);
}

static void t_a_long_note_arrives_in_parts(ctest_t *test) {
    core_str_t note;
    textparts_part_t first = rcfx_part(1, RECON_TEXT_NOTE, k_long_note, 0);
    textparts_part_t second = rcfx_part(1, RECON_TEXT_NOTE, k_long_note, 1);
    CHECK(test, strlen(k_long_note) <= RECON_NOTE_MAX);
    CHECK(test, with_note((uint8_t)strlen(k_long_note)));
    CHECK_EQ_U64(test, g_world.recon.pool_used, strlen(k_long_note));
    CHECK_EQ_U64(test, text_refusal(&second), RECON_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(test, text_refusal(&first), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_text(&g_world.recon, 1, RECON_TEXT_NOTE).len, 0);
    CHECK_EQ_U64(test, text_refusal(&first), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_put_text(&g_world, 1, RECON_TEXT_NOTE, k_long_note), RCFX_ACCEPTED);
    note = recon_text(&g_world.recon, 1, RECON_TEXT_NOTE);
    CHECK_EQ_MEM(test, note.ptr, note.len, k_long_note, strlen(k_long_note));
    CHECK_EQ_U64(test, text_refusal(&second), RCFX_NOTHING);
}

static void t_a_complete_note_refuses_other_content(ctest_t *test) {
    textparts_part_t other = rcfx_part(1, RECON_TEXT_NOTE, "Hire depositX", 0);
    textparts_part_t same = rcfx_part(1, RECON_TEXT_NOTE, "Hire deposit", 0);
    CHECK(test, with_note(12));
    CHECK_EQ_U64(test, text_refusal(&other), RECON_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(test, text_refusal(&same), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, text_refusal(&same), RCFX_NOTHING);
    other = rcfx_part(1, RECON_TEXT_NOTE, "Hire-deposit", 0);
    CHECK_EQ_U64(test, text_refusal(&other), RECON_REJECT_TEXT_DONE);
}

static void t_text_parts_need_a_declared_text_of_a_held_match(ctest_t *test) {
    textparts_part_t part = rcfx_part(1, RECON_TEXT_DISSOLVE, "Wrong", 0);
    CHECK(test, with_note(0));
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_TEXT_ORDER);
    part = rcfx_part(1, RECON_TEXT_NOTE, "Wrong", 0);
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_TEXT_ORDER);
    part = rcfx_part(2, RECON_TEXT_NOTE, "Wrong", 0);
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_UNKNOWN);
    part = rcfx_part(0, RECON_TEXT_NOTE, "Wrong", 0);
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_BAD_FIELD);
    part = rcfx_part(1, 3, "Wrong", 0);
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_BAD_FIELD);
    part = rcfx_part(1, RECON_TEXT_NOTE, "Bad\tbyte", 0);
    CHECK_EQ_U64(test, text_refusal(&part), RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 6);
}

static void t_a_text_rejection_names_the_match_and_the_field(ctest_t *test) {
    textparts_part_t part = rcfx_part(9, RECON_TEXT_DISSOLVE, "Wrong", 0);
    ev_t out[RCFX_FACTS_CAP];
    recon_rejected_t rejected;
    CHECK(test, with_note(0));
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_PUT_TEXT, &part, sizeof part, out), 1);
    rejected = rcfx_rejected(&out[0]);
    CHECK_EQ_U64(test, rejected.match, 9);
    CHECK_EQ_U64(test, rejected.kind, RECON_TEXT_DISSOLVE);
    CHECK_EQ_U64(test, rejected.command, RECON_PUT_TEXT);
    CHECK_EQ_U64(test, rejected.reason, RECON_REJECT_UNKNOWN);
}

static void t_a_dissolved_match_keeps_its_reason(ctest_t *test) {
    core_str_t why;
    CHECK(test, with_note(12));
    CHECK_EQ_U64(test, rcfx_put_text(&g_world, 1, RECON_TEXT_NOTE, "Hire deposit"), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Booked on the wrong night"), RCFX_ACCEPTED);
    why = recon_text(&g_world.recon, 1, RECON_TEXT_DISSOLVE);
    CHECK_EQ_MEM(test, why.ptr, why.len, "Booked on the wrong night", strlen("Booked on the wrong night"));
    CHECK_EQ_U64(test, recon_text(&g_world.recon, 1, RECON_TEXT_NOTE).len, 12);
    CHECK_EQ_U64(test, g_world.recon.pool_used, 12 + strlen("Booked on the wrong night"));
    CHECK_EQ_U64(test, recon_text(&g_world.recon, 1, 3).len, 0);
}

CTEST_SUITE("recon_text",
    {"a_long_note_arrives_in_parts", t_a_long_note_arrives_in_parts},
    {"a_complete_note_refuses_other_content", t_a_complete_note_refuses_other_content},
    {"text_parts_need_a_declared_text_of_a_held_match", t_text_parts_need_a_declared_text_of_a_held_match},
    {"a_text_rejection_names_the_match_and_the_field", t_a_text_rejection_names_the_match_and_the_field},
    {"a_dissolved_match_keeps_its_reason", t_a_dissolved_match_keeps_its_reason})
