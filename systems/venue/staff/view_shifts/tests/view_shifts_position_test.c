#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static staff_answered_shifts position_set(uint8_t outcome, uint8_t number, uint32_t added) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_POSITION, outcome);
    answered.position = number;
    answered.holder = added;
    return answered;
}

static void t_positions_are_listed_by_id(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_POSITIONS, STAFF_OUTCOME_READ);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "",
                        "5 positions.\n"
                        "  1 | barman | EUR 70.00\n"
                        "  2 | host | EUR 65.00\n"
                        "  3 | security | no pay\n"
                        "  4 | door | EUR 60.00\n"
                        "  5 | dj | EUR 90.00\n"));
    CHECK(test, view_shifts_vb_open() && vb_publish());
    CHECK(test, vb_says(&answered, "", "0 positions.\n"));
}

static void t_a_new_name_adds_a_position(ctest_t *test) {
    staff_answered_shifts wardrobe = position_set(STAFF_OUTCOME_CHANGED, 6, 1);
    staff_answered_shifts cloak = position_set(STAFF_OUTCOME_CHANGED, 7, 1);
    CHECK(test, vb_scene() && vb_position(6, "wardrobe", 5000) && vb_position(7, "cloak", SHIFTS_NO_PAY) && vb_publish());
    CHECK(test, vb_says(&wardrobe, "", "Added position wardrobe (id 6).\n  6 | wardrobe | EUR 50.00\n"));
    CHECK(test, vb_says(&cloak, "", "Added position cloak (id 7).\n  7 | cloak | no pay\n"));
}

static void t_a_known_name_changes_its_pay_or_stays(ctest_t *test) {
    staff_answered_shifts changed = position_set(STAFF_OUTCOME_CHANGED, 1, 0);
    staff_answered_shifts same = position_set(STAFF_OUTCOME_UNCHANGED, 1, 0);
    CHECK(test, vb_scene() && vb_position(VB_BARMAN, "barman", 7500) && vb_publish());
    CHECK(test, vb_says(&changed, "", "Changed position barman (id 1).\n  1 | barman | EUR 75.00\n"));
    CHECK(test, vb_says(&same, "", "Unchanged: position barman (id 1).\n  1 | barman | EUR 75.00\n"));
}

static void t_an_id_renames_or_changes_pay(ctest_t *test) {
    staff_answered_shifts renamed = position_set(STAFF_OUTCOME_CHANGED, 4, 0);
    staff_answered_shifts unpaid = position_set(STAFF_OUTCOME_CHANGED, 2, 0);
    staff_answered_shifts taken = position_set(STAFF_OUTCOME_REFUSED, 2, 0);
    taken.reason = STAFF_SHIFT_REASON_NAME_TAKEN;
    CHECK(test, vb_scene() && vb_position(VB_DOOR, "doorman", 6000) && vb_position(VB_HOST, "host", SHIFTS_NO_PAY));
    CHECK(test, vb_publish());
    CHECK(test, vb_says(&renamed, "", "Changed position doorman (id 4).\n  4 | doorman | EUR 60.00\n"));
    CHECK(test, vb_says(&unpaid, "", "Changed position host (id 2).\n  2 | host | no pay\n"));
    CHECK(test, vb_says(&taken, "", "Refused: a position with that name exists already.\n"));
}

static void t_the_thirty_third_position_is_refused(ctest_t *test) {
    staff_answered_shifts refused = position_set(STAFF_OUTCOME_REFUSED, 0, 0);
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_POSITIONS, STAFF_OUTCOME_READ);
    char name[32];
    refused.reason = STAFF_SHIFT_REASON_FULL_POSITIONS;
    CHECK(test, vb_scene());
    for (uint8_t number = 6; number <= 32; number++) {
        (void)snprintf(name, sizeof name, "helper %u", (unsigned)number);
        CHECK(test, vb_position(number, name, SHIFTS_NO_PAY));
    }
    CHECK(test, vb_publish());
    CHECK(test, vb_says(&refused, "", "Refused: there are 32 positions already; change one with set_position and its id.\n"));
    CHECK(test, vb_starts_with(&listed, "32 positions.\n"));
}

static void t_a_position_name_with_text_bytes_is_written_as_it_is(ctest_t *test) {
    staff_answered_shifts answered = position_set(STAFF_OUTCOME_CHANGED, 6, 1);
    CHECK(test, vb_scene() && vb_position(6, "caf\xC3\xA9 \xD0\xB1\xD0\xB0\xD1\x80", 100) && vb_publish());
    CHECK(test, vb_says(&answered, "", "Added position caf\xC3\xA9 \xD0\xB1\xD0\xB0\xD1\x80 (id 6).\n  6 | caf\xC3\xA9 \xD0\xB1\xD0\xB0\xD1\x80 | EUR 1.00\n"));
}

CTEST_SUITE("view_shifts_position",
            {"positions_are_listed_by_id", t_positions_are_listed_by_id},
            {"a_new_name_adds_a_position", t_a_new_name_adds_a_position},
            {"a_known_name_changes_its_pay_or_stays", t_a_known_name_changes_its_pay_or_stays},
            {"an_id_renames_or_changes_pay", t_an_id_renames_or_changes_pay},
            {"the_thirty_third_position_is_refused", t_the_thirty_third_position_is_refused},
            {"a_position_name_with_text_bytes_is_written_as_it_is", t_a_position_name_with_text_bytes_is_written_as_it_is})
