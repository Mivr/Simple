#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static staff_answered_records role_answer(uint8_t outcome, uint8_t position, uint8_t role) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_SET_ROLE, outcome);
    answered.position = position;
    answered.role = role;
    return answered;
}

static void t_a_position_now_counts_as_bar_staff(ctest_t *test) {
    staff_answered_records answered = role_answer(STAFF_OUTCOME_CHANGED, RB_BARMAN, STAFF_ROLE_BAR);
    CHECK(test, rb_scene() && rb_role(RB_BARMAN, STAFF_ROLE_BAR) && rb_publish());
    CHECK(test, rb_says(&answered, "", "Shifts of barman now count as bar staff.\n"
                                       "Positions: bar barman; door none; others not counted.\n"));
}

static void t_a_position_now_counts_as_door_staff(ctest_t *test) {
    staff_answered_records answered = role_answer(STAFF_OUTCOME_CHANGED, RB_DOOR, STAFF_ROLE_DOOR);
    CHECK(test, rb_scene() && rb_role(RB_DOOR, STAFF_ROLE_DOOR) && rb_role(RB_BARMAN, STAFF_ROLE_BAR) && rb_publish());
    CHECK(test, rb_says(&answered, "", "Shifts of door now count as door staff.\n"
                                       "Positions: bar barman; door door; others not counted.\n"));
}

static void t_a_position_can_stop_counting_as_staff(ctest_t *test) {
    staff_answered_records answered = role_answer(STAFF_OUTCOME_CHANGED, RB_BARMAN, STAFF_ROLE_NONE);
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&answered, "", "Shifts of barman no longer count as staff.\n"
                                       "Positions: bar none; door none; others not counted.\n"));
}

static void t_the_role_held_again_is_unchanged(ctest_t *test) {
    staff_answered_records bar = role_answer(STAFF_OUTCOME_UNCHANGED, RB_BARMAN, STAFF_ROLE_BAR);
    staff_answered_records door = role_answer(STAFF_OUTCOME_UNCHANGED, RB_DOOR, STAFF_ROLE_DOOR);
    staff_answered_records none = role_answer(STAFF_OUTCOME_UNCHANGED, RB_DJ, STAFF_ROLE_NONE);
    CHECK(test, rb_scene() && rb_role(RB_BARMAN, STAFF_ROLE_BAR) && rb_role(RB_DOOR, STAFF_ROLE_DOOR) && rb_publish());
    CHECK(test, rb_says(&bar, "", "Unchanged: barman already counts as bar staff.\n"
                                  "Positions: bar barman; door door; others not counted.\n"));
    CHECK(test, rb_starts_with(&door, "Unchanged: door already counts as door staff.\n"));
    CHECK(test, rb_starts_with(&none, "Unchanged: dj already counts as neither.\n"));
}

static void t_a_position_nobody_set_is_shown_by_number(ctest_t *test) {
    staff_answered_records answered = role_answer(STAFF_OUTCOME_CHANGED, 20, STAFF_ROLE_BAR);
    CHECK(test, rb_scene());
    CHECK(test, rb_starts_with(&answered, "Shifts of position 20 now count as bar staff.\n"));
}

static void t_a_role_refusal_is_told_with_the_words_of_its_reason(ctest_t *test) {
    staff_answered_records bad = role_answer(STAFF_OUTCOME_REFUSED, RB_BARMAN, 0);
    staff_answered_records unknown = role_answer(STAFF_OUTCOME_REFUSED, 20, STAFF_ROLE_BAR);
    bad.reason = STAFF_CONTRACT_REASON_BAD_FIELD;
    unknown.reason = STAFF_CONTRACT_REASON_UNKNOWN;
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&bad, "", "Refused: the role is not valid (a field outside its limits); nothing changed.\n"));
    CHECK(test, rb_says(&unknown, "", "Refused: the person, contract or position is not known; nothing changed.\n"));
}

static void t_a_role_past_the_last_one_is_not_recorded(ctest_t *test) {
    staff_answered_records answered = role_answer(STAFF_OUTCOME_CHANGED, RB_BARMAN, 3);
    staff_answered_records nobody = role_answer(STAFF_OUTCOME_UNCHANGED, 0, 0);
    CHECK(test, rb_scene());
    CHECK(test, rb_says_error(&answered, "", "Not changed: the change could not be recorded.\n"));
    CHECK(test, rb_says_error(&nobody, "", "Not changed: the change could not be recorded.\n"));
}

CTEST_SUITE("view_records_role",
            {"a_position_now_counts_as_bar_staff", t_a_position_now_counts_as_bar_staff},
            {"a_position_now_counts_as_door_staff", t_a_position_now_counts_as_door_staff},
            {"a_position_can_stop_counting_as_staff", t_a_position_can_stop_counting_as_staff},
            {"the_role_held_again_is_unchanged", t_the_role_held_again_is_unchanged},
            {"a_position_nobody_set_is_shown_by_number", t_a_position_nobody_set_is_shown_by_number},
            {"a_role_refusal_is_told_with_the_words_of_its_reason", t_a_role_refusal_is_told_with_the_words_of_its_reason},
            {"a_role_past_the_last_one_is_not_recorded", t_a_role_past_the_last_one_is_not_recorded})
