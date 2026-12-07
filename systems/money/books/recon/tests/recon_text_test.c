#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static const char long_note[] =
    "Deposit returned by the sound hire company for the summer terrace, paid back after the last open air night "
    "of the season; their receipt is in the drawer";

static bool with_note(const char *note, uint8_t missing) {
    books_recon_member_added line = world_member(0, BOOKS_MEMBER_LINE, 1, 4000);
    books_recon_member_added refund = world_reason(1, BOOKS_REASON_REFUND, -4000);
    world_setup();
    if (world_line(WORLD_MAIN, "2026-10-12", 4000) != 1 || world_add(&line) != WORLD_ACCEPTED) return false;
    refund.note_len = (uint8_t)strlen(note);
    if (missing == 0) return world_add_note(&refund, note) == WORLD_ACCEPTED;
    refund.note_len = 0;
    refund.text_missing = 1;
    refund.night = recon_world_day("2026-10-12");
    world_fold_member(&refund, NULL);
    return world_book()->n_members == 2 && world_book()->n_rejected == 0;
}

static bool note_is(uint32_t match, const char *text) {
    core_str_t note = recon_text(world_book(), match, BOOKS_RECON_TEXT_NOTE);
    return note.len == strlen(text) && memcmp(note.ptr, text, note.len) == 0;
}

static void t_a_long_note_arrives_whole_with_its_member(ctest_t *test) {
    CHECK(test, strlen(long_note) <= RECON_NOTE_MAX);
    CHECK(test, with_note(long_note, 0));
    CHECK_EQ_U64(test, world_book()->pool_used, strlen(long_note));
    CHECK(test, note_is(1, long_note));
    CHECK(test, !recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_NOTE));
    CHECK_EQ_U64(test, world_book()->n_refused, 0);
}

static void t_a_complete_note_refuses_other_content(ctest_t *test) {
    CHECK(test, with_note("Hire deposit", 0));
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "Hire-deposit");
    CHECK(test, note_is(1, "Hire deposit"));
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "Hire deposit");
    CHECK(test, note_is(1, "Hire deposit"));
    CHECK_EQ_U64(test, world_book()->pool_used, 12);
}

static void t_a_missing_note_is_filled_by_a_text_set(ctest_t *test) {
    CHECK(test, with_note("", 1));
    CHECK(test, recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_NOTE));
    CHECK(test, !recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_DISSOLVE));
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 0);
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "Hire deposit");
    CHECK(test, note_is(1, "Hire deposit"));
    CHECK(test, !recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_NOTE));
    CHECK_EQ_U64(test, world_book()->n_refused, 0);
}

static void t_text_sets_need_a_known_match_field_and_text(ctest_t *test) {
    CHECK(test, with_note("", 1));
    world_fold_text(2, BOOKS_RECON_TEXT_NOTE, "Wrong");
    world_fold_text(0, BOOKS_RECON_TEXT_NOTE, "Wrong");
    world_fold_text(1, 3, "Wrong");
    world_fold_text(1, 0, "Wrong");
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "");
    CHECK_EQ_U64(test, world_book()->n_refused, 5);
    CHECK_EQ_U64(test, world_book()->pool_used, 0);
    CHECK(test, recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_NOTE));
}

static void t_a_bad_note_or_a_missing_text_is_refused_by_the_check(ctest_t *test) {
    books_recon_member_added line = world_member(0, BOOKS_MEMBER_LINE, 1, 4000);
    books_recon_member_added refund = world_reason(1, BOOKS_REASON_REFUND, -4000);
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-12", 4000), 1);
    line.note_len = 4;
    CHECK_EQ_U64(test, world_add_note(&line, "Line"), BOOKS_RECON_REJECT_BAD_FIELD);
    line.note_len = 0;
    CHECK_EQ_U64(test, world_add(&line), WORLD_ACCEPTED);
    refund.note_len = 8;
    CHECK_EQ_U64(test, world_add_note(&refund, "Bad\tbyte"), BOOKS_RECON_REJECT_BAD_FIELD);
    refund.note_len = 9;
    CHECK_EQ_U64(test, world_add_note(&refund, "Bad\x7f" "bytes"), BOOKS_RECON_REJECT_BAD_FIELD);
    refund.note_len = 7;
    CHECK_EQ_U64(test, world_add_note(&refund, "Good one"), BOOKS_RECON_REJECT_BAD_FIELD);
    refund.note_len = 0;
    refund.text_missing = 1;
    CHECK_EQ_U64(test, world_add(&refund), BOOKS_RECON_REJECT_BAD_FIELD);
    refund.text_missing = 0;
    refund.note_len = 8;
    CHECK_EQ_U64(test, world_add_note(&refund, "Good one"), WORLD_ACCEPTED);
    CHECK(test, note_is(1, "Good one"));
}

static void t_a_dissolved_match_keeps_its_reason(ctest_t *test) {
    core_str_t why;
    CHECK(test, with_note("Hire deposit", 0));
    CHECK_EQ_U64(test, world_dissolve(1, "Booked on the wrong night"), WORLD_ACCEPTED);
    why = recon_text(world_book(), 1, BOOKS_RECON_TEXT_DISSOLVE);
    CHECK_EQ_MEM(test, why.ptr, why.len, "Booked on the wrong night", strlen("Booked on the wrong night"));
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 12);
    CHECK_EQ_U64(test, world_book()->pool_used, 12 + strlen("Booked on the wrong night"));
    CHECK_EQ_U64(test, recon_text(world_book(), 1, 3).len, 0);
}

CTEST_SUITE("recon_text",
    {"a_long_note_arrives_whole_with_its_member", t_a_long_note_arrives_whole_with_its_member},
    {"a_complete_note_refuses_other_content", t_a_complete_note_refuses_other_content},
    {"a_missing_note_is_filled_by_a_text_set", t_a_missing_note_is_filled_by_a_text_set},
    {"text_sets_need_a_known_match_field_and_text", t_text_sets_need_a_known_match_field_and_text},
    {"a_bad_note_or_a_missing_text_is_refused_by_the_check", t_a_bad_note_or_a_missing_text_is_refused_by_the_check},
    {"a_dissolved_match_keeps_its_reason", t_a_dissolved_match_keeps_its_reason})
