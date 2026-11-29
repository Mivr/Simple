#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_shift_t g_v[SHIFTS_PER_EVENT];

enum { FAR_EVENT = 1000 };

static uint8_t last_reason(unsigned n) {
    return n == 1 ? sfx_reason(&g_w) : 0xFF;
}

static void fold_row(unsigned event, uint8_t position, uint8_t slot) {
    shifts_row_set_t rs;
    memset(&rs, 0, sizeof rs);
    sfx_event_id(rs.event, event);
    rs.row.position = position;
    rs.row.slot = slot;
    rs.row.flags = SHIFTS_ROW_ADDED;
    rs.row.pay_cents = SHIFTS_NO_PAY;
    sfx_fold(&g_w.staff, SHIFTS_ROW_SET, &rs, sizeof rs);
}

static void fold_note(unsigned event, uint8_t slot) {
    shifts_note_t n = sfx_note(event, SFX_DOOR, slot, "invented note");
    sfx_fold(&g_w.staff, SHIFTS_NOTE_SET, &n, sizeof n);
}

static void t_the_32nd_position_fits_and_the_33rd_is_refused(ctest_t *t) {
    char name[16];
    shifts_position_t p;
    unsigned i;
    CHECK(t, sfx_scene(&g_w));
    for (i = 5; i <= SHIFTS_POSITIONS_CAP; i++) {
        CHECK(t, snprintf(name, sizeof name, "position %u", i) > 0);
        p = sfx_position(0, name, 100);
        CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p)), 0);
    }
    CHECK(t, shifts_position(&g_w.staff, 32) != NULL);
    p = sfx_position(0, "one too many", 100);
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p)), SHIFTS_REJECT_FULL_POSITIONS);
    p = sfx_position(32, "renamed", 100);
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p)), 0);
}

static void t_the_64th_series_fits_and_the_65th_is_refused(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_HOST, 1, 0, 0)};
    unsigned s;
    CHECK(t, sfx_scene(&g_w));
    for (s = 4; s <= 66; s++) {
        CHECK(t, sfx_calendar_series(&g_w, s, "Invented Series"));
        CHECK_EQ_U64(t, sfx_defaults(&g_w, s, l, 1, SFX_T0), 2);
        CHECK_EQ_U64(t, sfx_reason(&g_w), 0);
        CHECK(t, sfx_calendar_drop_series(&g_w, s));
    }
    CHECK_EQ_U64(t, g_w.staff.n_series, SHIFTS_SERIES_CAP);
    CHECK(t, sfx_calendar_series(&g_w, 67, "Invented Series"));
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 67, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_FULL_SERIES);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_reason(&g_w), 0);
}

static void fill_entries(unsigned n) {
    unsigned i;
    for (i = 0; i < n; i++) fold_row(FAR_EVENT + i, SFX_DOOR, 1);
}

static void t_the_704th_entry_fits_and_then_every_new_row_is_refused(ctest_t *t) {
    shifts_note_t n = sfx_note(2, SFX_HOST, 1, "x");
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_link(&g_w, 2, 3));
    fill_entries(SHIFTS_EVENTS_CAP - 1);
    CHECK(t, !shifts_store_full(&g_w.staff));
    CHECK_EQ_U64(t, last_reason(sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX)), 0);
    CHECK(t, shifts_store_full(&g_w.staff));
    CHECK_EQ_U64(t, last_reason(sfx_assign(&g_w, 2, SFX_BARMAN, 1, SFX_ALEX)), SHIFTS_REJECT_FULL_EVENTS);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_DOOR, 0)), SHIFTS_REJECT_FULL_EVENTS);
    CHECK_EQ_U64(t, last_reason(sfx_remove(&g_w, 2, SFX_BARMAN, 1)), SHIFTS_REJECT_FULL_EVENTS);
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n)), SHIFTS_REJECT_FULL_EVENTS);
    CHECK_EQ_U64(t, last_reason(sfx_assign(&g_w, 1, SFX_BARMAN, 2, SFX_SAM)), 0);
}

static void t_a_tick_freezes_nothing_while_the_store_is_full(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    fill_entries(SHIFTS_EVENTS_CAP);
    CHECK(t, shifts_store_full(&g_w.staff));
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 0);
    CHECK_EQ_U64(t, g_w.staff.n_rejected, 0);
    CHECK(t, sfx_remove(&g_w, FAR_EVENT, SFX_DOOR, 1) == 1 && !shifts_store_full(&g_w.staff));
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_EVENT_FROZEN);
}

static void t_the_16th_shift_fits_and_the_17th_is_refused(ctest_t *t) {
    unsigned i;
    CHECK(t, sfx_scene(&g_w));
    for (i = 0; i < SHIFTS_PER_EVENT; i++) CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_DOOR, 0)), 0);
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 2)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_HOST, 0)), SHIFTS_REJECT_FULL_EVENT);
}

static void sixteen_rows_with_one_open_default(void) {
    shifts_line_t twelve[1] = {sfx_line(SFX_BARMAN, 12, 0, 0)}, host[1] = {sfx_line(SFX_HOST, 1, 0, 0)};
    uint8_t slot;
    (void)sfx_defaults(&g_w, 3, twelve, 1, SFX_T0);
    for (slot = 1; slot <= 12; slot++) (void)sfx_remove(&g_w, 1, SFX_BARMAN, slot);
    for (slot = 1; slot <= 4; slot++) (void)sfx_add(&g_w, 1, SFX_DOOR, 0);
    (void)sfx_defaults(&g_w, 3, host, 1, SFX_T0);
}

static void t_sixteen_rows_refuse_a_new_row_for_an_open_default(ctest_t *t) {
    shifts_note_t n = sfx_note(1, SFX_HOST, 1, "x");
    CHECK(t, sfx_scene(&g_w));
    sixteen_rows_with_one_open_default();
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 1)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 1, SFX_HOST, 1), 0);
    CHECK_EQ_U64(t, last_reason(sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_ALEX)), SHIFTS_REJECT_FULL_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_remove(&g_w, 1, SFX_HOST, 1)), SHIFTS_REJECT_FULL_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n)), SHIFTS_REJECT_FULL_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 1, SFX_DOOR, 0)), SHIFTS_REJECT_FULL_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_assign(&g_w, 1, SFX_DOOR, 1, SFX_ALEX)), 0);
}

static void t_a_new_slot_above_255_is_refused(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    fold_row(2, SFX_DOOR, 254);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_DOOR, 0)), 0);
    CHECK_EQ_U64(t, sfx_person_on(&g_w, 2, SFX_DOOR, 255), 0);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_DOOR, 0)), SHIFTS_REJECT_FULL_EVENT);
    CHECK_EQ_U64(t, last_reason(sfx_add(&g_w, 2, SFX_HOST, 0)), 0);
}

static void t_the_512th_note_fits_and_the_513th_is_refused(ctest_t *t) {
    shifts_note_t n = sfx_note(1, SFX_BARMAN, 1, "the 512th");
    unsigned i;
    CHECK(t, sfx_scene(&g_w));
    for (i = 0; i < SHIFTS_NOTES_CAP - 1; i++) fold_note(FAR_EVENT + i / 16, (uint8_t)(1 + i % 16));
    CHECK_EQ_U64(t, g_w.staff.n_notes, SHIFTS_NOTES_CAP - 1);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n), 2);
    CHECK_EQ_U64(t, g_w.staff.n_notes, SHIFTS_NOTES_CAP);
    n = sfx_note(1, SFX_BARMAN, 2, "the 513th");
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n)), SHIFTS_REJECT_FULL_NOTES);
    n = sfx_note(1, SFX_BARMAN, 1, "changed while full");
    CHECK_EQ_U64(t, last_reason(sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n)), 0);
}

static void t_a_set_of_12_shifts_fits_and_13_are_refused(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 12, 0, 0), sfx_line(SFX_HOST, 1, 0, 0)};
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_reason(&g_w), 0);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 12);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 2, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_BAD_DEFAULTS);
    l[0].count = 13;
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_REJECTED);
    CHECK_EQ_U64(t, shifts_defaults(&g_w.staff, g_w.staff.series[0].series)->n_heads, 12);
}

CTEST_SUITE("shifts_capacity",
    {"the_32nd_position_fits_and_the_33rd_is_refused", t_the_32nd_position_fits_and_the_33rd_is_refused},
    {"the_64th_series_fits_and_the_65th_is_refused", t_the_64th_series_fits_and_the_65th_is_refused},
    {"the_704th_entry_fits_and_then_every_new_row_is_refused",
     t_the_704th_entry_fits_and_then_every_new_row_is_refused},
    {"a_tick_freezes_nothing_while_the_store_is_full", t_a_tick_freezes_nothing_while_the_store_is_full},
    {"the_16th_shift_fits_and_the_17th_is_refused", t_the_16th_shift_fits_and_the_17th_is_refused},
    {"sixteen_rows_refuse_a_new_row_for_an_open_default", t_sixteen_rows_refuse_a_new_row_for_an_open_default},
    {"a_new_slot_above_255_is_refused", t_a_new_slot_above_255_is_refused},
    {"the_512th_note_fits_and_the_513th_is_refused", t_the_512th_note_fits_and_the_513th_is_refused},
    {"a_set_of_12_shifts_fits_and_13_are_refused", t_a_set_of_12_shifts_fits_and_13_are_refused})
