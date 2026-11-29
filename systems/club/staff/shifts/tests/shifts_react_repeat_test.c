#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_slice_t g_before;

static uint8_t assign_reason(uint8_t position, uint8_t slot, uint32_t person) {
    shifts_put_t command = sfx_put(1, position, slot, person);
    if (sfx_send(&g_w, SHIFTS_ASSIGN, &command, sizeof command) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static bool rejection_names(uint8_t position, uint8_t slot, uint32_t person) {
    shifts_rejected_t refusal;
    return sfx_rejection(&g_w, &refusal) && refusal.position == position && refusal.slot == slot &&
           refusal.person == person;
}

static void t_the_same_assignment_again_emits_nothing_and_keeps_the_slice(ctest_t *t) {
    unsigned logged;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX), 1);
    logged = g_w.n_log;
    g_before = g_w.staff;
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX), 0);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX), 0);
    CHECK_EQ_U64(t, g_w.n_log, logged);
    CHECK_EQ_MEM(t, &g_w.staff, sizeof g_w.staff, &g_before, sizeof g_before);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_HOST, 1), SFX_ALEX);
}

static void t_another_position_with_an_open_shift_is_refused_as_twice(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, assign_reason(SFX_BARMAN, 1, SFX_ALEX), SHIFTS_REJECT_TWICE);
    CHECK(t, rejection_names(SFX_HOST, 1, SFX_ALEX));
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_BARMAN, 1), 0);
}

static void t_another_position_without_an_open_shift_keeps_the_check_order(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_SAM), 1);
    CHECK_EQ_U64(t, assign_reason(SFX_HOST, 1, SFX_ALEX), SHIFTS_REJECT_TAKEN);
    CHECK(t, rejection_names(SFX_HOST, 1, SFX_SAM));
    CHECK_EQ_U64(t, assign_reason(SFX_DOOR, 1, SFX_ALEX), SHIFTS_REJECT_NO_SHIFT);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_HOST, 1), SFX_SAM);
}

static void t_another_person_on_a_held_shift_is_refused_as_taken(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_SAM), 1);
    CHECK_EQ_U64(t, assign_reason(SFX_HOST, 1, SFX_KIM), SHIFTS_REJECT_TAKEN);
    CHECK(t, rejection_names(SFX_HOST, 1, SFX_SAM));
}

static void t_a_second_slot_of_the_held_position_is_refused_as_twice(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, assign_reason(SFX_BARMAN, 2, SFX_ALEX), SHIFTS_REJECT_TWICE);
    CHECK(t, rejection_names(SFX_BARMAN, 1, SFX_ALEX));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 0);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_BARMAN, 1), SFX_ALEX);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_BARMAN, 2), 0);
}

static void t_unassign_and_remove_repeated_change_nothing_more(ctest_t *t) {
    unsigned logged;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 2, SFX_DOOR, 1), 1);
    logged = g_w.n_log;
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 2, SFX_DOOR, 1), 0);
    CHECK_EQ_U64(t, g_w.n_log, logged);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 2, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_ROW_DROPPED);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 2, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_NO_SHIFT);
    CHECK(t, sfx_entry(&g_w.staff, 2) == NULL);
}

CTEST_SUITE("shifts_react_repeat",
    {"the_same_assignment_again_emits_nothing_and_keeps_the_slice",
     t_the_same_assignment_again_emits_nothing_and_keeps_the_slice},
    {"another_position_with_an_open_shift_is_refused_as_twice",
     t_another_position_with_an_open_shift_is_refused_as_twice},
    {"another_position_without_an_open_shift_keeps_the_check_order",
     t_another_position_without_an_open_shift_keeps_the_check_order},
    {"another_person_on_a_held_shift_is_refused_as_taken", t_another_person_on_a_held_shift_is_refused_as_taken},
    {"a_second_slot_of_the_held_position_is_refused_as_twice", t_a_second_slot_of_the_held_position_is_refused_as_twice},
    {"unassign_and_remove_repeated_change_nothing_more", t_unassign_and_remove_repeated_change_nothing_more})
