#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/src/planner_part.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum { WORDS_CODE_SHIFT = 14, WORDS_OTHER_SHIFT = 17, WORDS_ITEM = 5, WORDS_OTHER = 9 };

static bool five_lines(void) {
    if (!scene_open() || !scene_match_world()) return false;
    for (uint32_t line = 1; line <= WORDS_ITEM; line++) {
        if (scene_line(1, "2026-11-10", -40, SCENE_KIND_FEE) != line) return false;
    }
    return true;
}

static uint32_t word_of(uint8_t code) {
    uint32_t other = code >= PLANNER_CODE_LINE && code != PLANNER_CODE_LINKED ? WORDS_OTHER - 1u : 0u;
    return (WORDS_ITEM - 1u) | (uint32_t)code << WORDS_CODE_SHIFT | other << WORDS_OTHER_SHIFT;
}

static bool round_trips(uint8_t code) {
    rules_item item;
    uint32_t word = 0;
    if (!planner_item_of(scene_book(), word_of(code), &item) || item.item != WORDS_ITEM) return false;
    if (planner_code_of(&item.candidates[0]) != code) return false;
    return planner_item_word(&item, &word) && word == word_of(code);
}

static void t_an_item_word_round_trips_for_each_rule(ctest_t *test) {
    rules_item item;
    CHECK(test, five_lines());
    for (uint8_t code = 0; code < PLANNER_CODE_NONE; code++) CHECK(test, round_trips(code));
    CHECK(test, planner_item_of(scene_book(), word_of(PLANNER_CODE_REQUEST), &item));
    CHECK(test, item.candidates[0].refs[0] == WORDS_OTHER && item.candidates[0].kind == BOOKS_MEMBER_REQUEST);
    CHECK(test, planner_item_of(scene_book(), word_of(PLANNER_CODE_CARD_INCOME), &item));
    CHECK_EQ_I64(test, item.candidates[0].night, scene_day("2026-11-09"));
    CHECK(test, !planner_item_of(scene_book(), 0, NULL));
}

static void t_an_item_without_a_certain_rule_has_no_word(ctest_t *test) {
    rules_item item;
    uint32_t word = 7;
    CHECK(test, five_lines() && planner_item_of(scene_book(), word_of(PLANNER_CODE_LINE), &item));
    CHECK(test, !planner_item_word(&item, NULL) && word == 7);
    item.candidates[0].transit = 1;
    CHECK(test, !planner_item_word(&item, &word));
    item.candidates[0].transit = 0;
    item.candidates[0].certain = 0;
    CHECK(test, !planner_item_word(&item, &word));
    item.candidates[0].certain = 1;
    item.item = 0;
    CHECK(test, !planner_item_word(&item, &word) && word == 7);
}

static void t_a_failed_word_keeps_its_kind_member_and_match(ctest_t *test) {
    planner_failure failure = planner_failing(PLANNER_FAIL_SPAN, 3, 0, 4242);
    planner_outcome outcome = planner_outcome_of(planner_failed_word(&failure));
    CHECK_EQ_I64(test, outcome.failure, PLANNER_FAIL_SPAN);
    CHECK_EQ_I64(test, outcome.member, 3);
    CHECK_EQ_I64(test, outcome.match, 4242);
    failure = planner_failing(PLANNER_FAIL_REJECTED, 31, BOOKS_RECON_REJECT_FULL, 9);
    outcome = planner_outcome_of(planner_failed_word(&failure));
    CHECK_EQ_I64(test, outcome.failure, PLANNER_FAIL_REJECTED);
    CHECK_EQ_I64(test, outcome.member, 31);
    CHECK_EQ_I64(test, outcome.aux, BOOKS_RECON_REJECT_FULL);
    CHECK_EQ_I64(test, outcome.match, 0);
    outcome = planner_outcome_of(0x01A47FFFu);
    CHECK_EQ_I64(test, outcome.failure, PLANNER_FAIL_NONE);
    CHECK_EQ_I64(test, outcome.match, 0x7FFF);
    CHECK_EQ_I64(test, outcome.note, 0);
    CHECK_EQ_I64(test, outcome.member, 9);
    CHECK_EQ_I64(test, outcome.code, 3);
}

static core_str_t text_of(const char *text) {
    core_str_t found = {text, strlen(text)};
    return found;
}

static void t_apply_lines_read_back_and_refuse_bad_text(ctest_t *test) {
    core_str_t none = {NULL, 40};
    uint32_t item = 0, outcome = 0;
    CHECK_EQ_U64(test, planner_apply_lines(text_of("0000000a 80e00001\n00000001 0000000")), 1);
    CHECK(test, planner_apply_line(text_of("0000000a 80e00001\n"), 0, &item, &outcome));
    CHECK_EQ_I64(test, item, 10);
    CHECK_EQ_I64(test, outcome, 0x80E00001u);
    CHECK(test, !planner_apply_line(text_of("0000000A 80e00001\n"), 0, &item, &outcome));
    CHECK(test, !planner_apply_line(text_of("0000000a-80e00001\n"), 0, &item, &outcome));
    CHECK(test, !planner_apply_line(text_of("0000000a 80e00001 "), 0, &item, &outcome));
    CHECK(test, !planner_apply_line(text_of("0000000a 80e0000g\n"), 0, &item, &outcome));
    CHECK(test, !planner_apply_line(text_of("0000000a 80e00001\n"), 1, &item, &outcome));
    CHECK(test, !planner_apply_line(text_of("0000000a 80e00001\n"), 0, NULL, &outcome));
    CHECK_EQ_I64(test, planner_apply_lines(none), 0);
    CHECK_EQ_I64(test, planner_note_lines(none), 0);
}

static void t_note_lines_read_back_and_refuse_bad_text(ctest_t *test) {
    uint8_t note = 0, code = 0;
    CHECK_EQ_U64(test, planner_note_lines(text_of("00000000\n00000305\n0000")), 2);
    CHECK_EQ_U64(test, planner_note_line(text_of("00000000\n00000305\n"), 1, &note, &code), true);
    CHECK_EQ_I64(test, note, 5);
    CHECK_EQ_I64(test, code, 3);
    CHECK_EQ_U64(test, planner_note_line(text_of("00000000\n"), 0, &note, &code), true);
    CHECK_EQ_I64(test, note, 0);
    CHECK_EQ_I64(test, code, 0);
    CHECK(test, !planner_note_line(text_of("00000305 "), 0, &note, &code));
    CHECK(test, !planner_note_line(text_of("0000030x\n"), 0, &note, &code));
    CHECK(test, !planner_note_line(text_of("00000305\n"), 1, &note, &code));
    CHECK(test, !planner_note_line(text_of("00000305\n"), 0, &note, NULL));
}

CTEST_SUITE("planner_words", {"an_item_word_round_trips_for_each_rule", t_an_item_word_round_trips_for_each_rule},
            {"an_item_without_a_certain_rule_has_no_word", t_an_item_without_a_certain_rule_has_no_word},
            {"a_failed_word_keeps_its_kind_member_and_match", t_a_failed_word_keeps_its_kind_member_and_match},
            {"apply_lines_read_back_and_refuse_bad_text", t_apply_lines_read_back_and_refuse_bad_text},
            {"note_lines_read_back_and_refuse_bad_text", t_note_lines_read_back_and_refuse_bad_text})
