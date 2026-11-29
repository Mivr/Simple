#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;

static uint8_t put(uint16_t type, shifts_put_t p) {
    if (sfx_send(&g_w, type, &p, sizeof p) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static bool row_fact(shifts_row_set_t *out) {
    return g_w.n_facts >= 1 && ev_get(&g_w.facts[0], &shifts_types[11], out, sizeof *out);
}

static void t_assign_overlays_a_default_shift_with_a_new_row(ctest_t *t) {
    shifts_row_set_t rs;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 2, SFX_SAM)), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.position, SFX_BARMAN);
    CHECK_EQ_U64(t, rs.row.slot, 2);
    CHECK_EQ_U64(t, rs.row.flags, 0);
    CHECK_EQ_U64(t, rs.row.person, SFX_SAM);
    CHECK_EQ_I64(t, rs.row.start_offset, -60);
    CHECK_EQ_I64(t, rs.row.pay_cents, SHIFTS_NO_PAY);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_BARMAN, 2), SFX_SAM);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 2, SFX_SAM), 0);
}

static void t_assign_with_fixed_times_and_pay_flags_them(ctest_t *t) {
    shifts_put_t p = sfx_put_times(1, SFX_HOST, 1, SFX_KIM, -90, 30);
    shifts_row_set_t rs;
    CHECK(t, sfx_scene(&g_w));
    p.fix = SHIFTS_FIX_TIMES | SHIFTS_FIX_PAY;
    p.pay_cents = 0;
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, p), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.flags, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED);
    CHECK_EQ_I64(t, rs.row.start_offset, -90);
    CHECK_EQ_I64(t, rs.row.end_offset, 30);
    CHECK_EQ_I64(t, rs.row.pay_cents, 0);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_pay(1, SFX_HOST, 1, SFX_KIM, SHIFTS_NO_PAY)), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_I64(t, rs.row.pay_cents, SHIFTS_NO_PAY);
    CHECK_EQ_I64(t, rs.row.start_offset, -90);
}

static void t_assign_rejects_a_malformed_command(ctest_t *t) {
    shifts_put_t p = sfx_put(1, SFX_BARMAN, 1, SFX_ALEX);
    CHECK(t, sfx_scene(&g_w));
    p.reserved = 1;
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, p), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 0, SFX_ALEX)), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 1, 0)), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, 0, 1, SFX_ALEX)), SHIFTS_REJECT_MALFORMED);
    p = sfx_put(1, SFX_BARMAN, 1, SFX_ALEX);
    p.fix = 4;
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, p), SHIFTS_REJECT_MALFORMED);
    p = sfx_put_pay(1, SFX_BARMAN, 1, SFX_ALEX, 10);
    p.end_offset = 5;
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, p), SHIFTS_REJECT_MALFORMED);
    p = sfx_put_times(1, SFX_BARMAN, 1, SFX_ALEX, 0, 10);
    p.pay_cents = 5;
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, p), SHIFTS_REJECT_MALFORMED);
}

static void t_assign_rejects_an_event_position_or_person_it_cannot_take(ctest_t *t) {
    shifts_rejected_t r;
    uint8_t id[CLUB_ID_BYTES];
    sfx_event_id(id, 9);
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_draft(&g_w, 7, "Only A Name"));
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(9, 9, 1, 99)), SHIFTS_REJECT_NO_EVENT);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_MEM(t, r.id, CLUB_ID_BYTES, id, CLUB_ID_BYTES);
    CHECK_EQ_U64(t, r.command, SHIFTS_ASSIGN);
    CHECK_EQ_U64(t, r.person, 99);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(7, SFX_BARMAN, 1, SFX_ALEX)), SHIFTS_REJECT_NO_EVENT);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, 9, 1, 99)), SHIFTS_REJECT_NO_POSITION);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 3, 99)), SHIFTS_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 3, SFX_JO)), SHIFTS_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_BARMAN, 3, SFX_ALEX)), SHIFTS_REJECT_NO_SHIFT);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put(1, SFX_DOOR, 1, SFX_ALEX)), SHIFTS_REJECT_NO_SHIFT);
}

static void t_assign_rejects_a_taken_shift_twice_and_bad_fixed_values(ctest_t *t) {
    shifts_rejected_t r;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 1, SFX_SAM, 0, 9999)), SHIFTS_REJECT_TAKEN);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.person, SFX_ALEX);
    CHECK_EQ_U64(t, r.slot, 1);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 2, SFX_ALEX, 0, 9999)), SHIFTS_REJECT_TWICE);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.position, SFX_BARMAN);
    CHECK_EQ_U64(t, r.slot, 1);
    CHECK_EQ_U64(t, r.person, SFX_ALEX);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 2, SFX_SAM, 0, 1441)), SHIFTS_REJECT_BAD_TIME);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 2, SFX_SAM, -1441, 0)), SHIFTS_REJECT_BAD_TIME);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 2, SFX_SAM, 420, 0)), SHIFTS_REJECT_BAD_TIME);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_times(1, SFX_BARMAN, 2, SFX_SAM, 419, 0)), 0);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_pay(1, SFX_HOST, 1, SFX_KIM, -2)), SHIFTS_REJECT_BAD_PAY);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_pay(1, SFX_HOST, 1, SFX_KIM, SHIFTS_PAY_MAX_CENTS + 1)),
                 SHIFTS_REJECT_BAD_PAY);
    CHECK_EQ_U64(t, put(SHIFTS_ASSIGN, sfx_put_pay(1, SFX_HOST, 1, SFX_KIM, SHIFTS_PAY_MAX_CENTS)), 0);
}

static void t_unassign_opens_the_shift_and_then_changes_nothing(ctest_t *t) {
    shifts_key_t k = sfx_key(1, SFX_BARMAN, 1);
    shifts_row_set_t rs;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, SFX_BARMAN, 1), 1);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.person, 0);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_BARMAN, 1), 0);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, SFX_BARMAN, 1), 0);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, SFX_HOST, 1), 0);
    k.reserved[0] = 1;
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_UNASSIGN, &k, sizeof k), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, SFX_BARMAN, 0), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, 0, 1), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 9, SFX_BARMAN, 1), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_NO_EVENT);
    CHECK_EQ_U64(t, sfx_unassign(&g_w, 1, SFX_BARMAN, 3), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_NO_SHIFT);
}

static void t_add_numbers_past_the_highest_slot_and_takes_default_times(ctest_t *t) {
    shifts_row_set_t rs;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put(1, SFX_BARMAN, 0, 0)), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.slot, 3);
    CHECK_EQ_U64(t, rs.row.flags, SHIFTS_ROW_ADDED);
    CHECK_EQ_I64(t, rs.row.start_offset, -60);
    CHECK_EQ_I64(t, rs.row.end_offset, 60);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put(2, SFX_DOOR, 0, SFX_KIM)), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.slot, 1);
    CHECK_EQ_U64(t, rs.row.person, SFX_KIM);
    CHECK_EQ_I64(t, rs.row.start_offset, 0);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put_times(2, SFX_DOOR, 0, 0, -15, 30)), 0);
    CHECK(t, row_fact(&rs));
    CHECK_EQ_U64(t, rs.row.slot, 2);
    CHECK_EQ_U64(t, rs.row.flags, SHIFTS_ROW_ADDED | SHIFTS_ROW_TIMES_FIXED);
    CHECK_EQ_I64(t, rs.row.end_offset, 30);
}

static void t_add_rejects_in_check_order(ctest_t *t) {
    shifts_put_t p = sfx_put(2, SFX_DOOR, 1, 0);
    shifts_rejected_t r;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, put(SHIFTS_ADD, p), SHIFTS_REJECT_MALFORMED);
    p = sfx_put(2, SFX_DOOR, 0, 0);
    p.fix = 8;
    CHECK_EQ_U64(t, put(SHIFTS_ADD, p), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put(9, 9, 0, 99)), SHIFTS_REJECT_NO_EVENT);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put(2, 9, 0, 99)), SHIFTS_REJECT_NO_POSITION);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put(2, SFX_DOOR, 0, SFX_JO)), SHIFTS_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_HOST, SFX_SAM), 1);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put_times(2, SFX_DOOR, 0, SFX_SAM, 0, 9999)), SHIFTS_REJECT_TWICE);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.position, SFX_HOST);
    CHECK_EQ_U64(t, r.slot, 1);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put_times(2, SFX_DOOR, 0, 0, 0, -240)), SHIFTS_REJECT_BAD_TIME);
    CHECK_EQ_U64(t, put(SHIFTS_ADD, sfx_put_pay(2, SFX_DOOR, 0, 0, -5)), SHIFTS_REJECT_BAD_PAY);
    CHECK_EQ_U64(t, g_w.staff.n_rejected, 8);
}

CTEST_SUITE("shifts_react_assign",
    {"assign_overlays_a_default_shift_with_a_new_row", t_assign_overlays_a_default_shift_with_a_new_row},
    {"assign_with_fixed_times_and_pay_flags_them", t_assign_with_fixed_times_and_pay_flags_them},
    {"assign_rejects_a_malformed_command", t_assign_rejects_a_malformed_command},
    {"assign_rejects_an_event_position_or_person_it_cannot_take",
     t_assign_rejects_an_event_position_or_person_it_cannot_take},
    {"assign_rejects_a_taken_shift_twice_and_bad_fixed_values",
     t_assign_rejects_a_taken_shift_twice_and_bad_fixed_values},
    {"unassign_opens_the_shift_and_then_changes_nothing", t_unassign_opens_the_shift_and_then_changes_nothing},
    {"add_numbers_past_the_highest_slot_and_takes_default_times",
     t_add_numbers_past_the_highest_slot_and_takes_default_times},
    {"add_rejects_in_check_order", t_add_rejects_in_check_order})
