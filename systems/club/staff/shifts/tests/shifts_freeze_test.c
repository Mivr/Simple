#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_slice_t g_before;
static shifts_shift_t g_v[SHIFTS_PER_EVENT];
static ev_t g_out[2];

static bool world_with_old_defaults(void) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 2, -60, 60), sfx_line(SFX_HOST, 1, -30, 0)};
    sfx_reset(&g_w);
    return sfx_positions(&g_w) && sfx_calendar_series(&g_w, 3, "Velvet Nights") &&
           sfx_defaults(&g_w, 3, l, 2, SFX_T0 - 100 * SFX_DAY) == 2 &&
           sfx_person(&g_w, "Alex Example", "alex@example.test") == SFX_ALEX;
}

static bool night(unsigned event, int64_t start_utc, bool with_series) {
    if (!sfx_calendar_event(&g_w, event, start_utc, start_utc + 5 * SFX_HOUR)) return false;
    return !with_series || sfx_calendar_link(&g_w, event, 3);
}

static bool frozen_fact(unsigned i, shifts_frozen_t *out) {
    return i < g_w.n_facts && ev_get(&g_w.facts[i], &shifts_types[14], out, sizeof *out);
}

static void t_a_tick_freezes_only_started_events_of_the_last_31_days(ctest_t *t) {
    shifts_frozen_t f;
    uint8_t series[CLUB_ID_BYTES];
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(10, SFX_T0 - 31 * SFX_DAY - 1, true) && night(11, SFX_T0 - 5 * SFX_DAY, true));
    CHECK(t, night(12, SFX_T0 + 1, true) && night(13, SFX_T0 - SFX_DAY, false));
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    CHECK(t, frozen_fact(0, &f));
    CHECK_EQ_U64(t, f.event[15], 11);
    sfx_series_id(series, 3);
    CHECK_EQ_MEM(t, f.series, CLUB_ID_BYTES, series, CLUB_ID_BYTES);
    CHECK_EQ_I64(t, f.start_utc, SFX_T0 - 5 * SFX_DAY);
    CHECK_EQ_I64(t, f.end_utc, SFX_T0 - 5 * SFX_DAY + 5 * SFX_HOUR);
    CHECK_EQ_U64(t, g_w.facts[0].h.corr, 7);
    CHECK_EQ_U64(t, g_w.facts[0].h.mono_ms, 900);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 0);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + 1), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + 1 + 31 * SFX_DAY), 0);
    CHECK(t, sfx_entry(&g_w.staff, 10) == NULL && sfx_entry(&g_w.staff, 13) == NULL);
}

static void t_an_event_exactly_31_days_old_is_still_frozen(ctest_t *t) {
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(10, SFX_T0 - 31 * SFX_DAY, true));
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 10)->state, SHIFTS_ENTRY_FROZEN);
}

static void t_at_most_two_events_freeze_per_tick_in_start_order(ctest_t *t) {
    shifts_frozen_t f;
    unsigned i;
    CHECK(t, world_with_old_defaults());
    for (i = 0; i < 5; i++) CHECK(t, night(20 + i, SFX_T0 - (int64_t)(5 - i) * SFX_DAY, true));
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 2);
    CHECK(t, frozen_fact(0, &f) && f.event[15] == 20);
    CHECK(t, frozen_fact(1, &f) && f.event[15] == 21);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + 1), 2);
    CHECK(t, frozen_fact(0, &f) && f.event[15] == 22);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + 2), 1);
    CHECK(t, frozen_fact(0, &f) && f.event[15] == 24);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + 3), 0);
    CHECK_EQ_U64(t, g_w.staff.n_events, 5);
}

static void t_a_second_tick_for_a_frozen_event_emits_nothing(ctest_t *t) {
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(11, SFX_T0 - SFX_HOUR, true));
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    memcpy(&g_before, &g_w.staff, sizeof g_before);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 0);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + SFX_DAY), 0);
    CHECK_EQ_MEM(t, &g_w.staff, sizeof g_w.staff, &g_before, sizeof g_before);
}

static void t_frozen_times_and_pay_stay_after_later_edits(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_BARMAN, 1, -120, 0)};
    shifts_position_t p = sfx_position(SFX_BARMAN, "barman", 9900);
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(11, SFX_T0 - SFX_HOUR, true));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 11, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p), 1);
    CHECK(t, night(11, SFX_T0 + 3 * SFX_HOUR, false));
    CHECK_EQ_U64(t, sfx_view(&g_w, 11, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, g_v[0].person, SFX_ALEX);
    CHECK_EQ_I64(t, g_v[0].start_utc, SFX_T0 - 2 * SFX_HOUR);
    CHECK_EQ_I64(t, g_v[0].end_utc, SFX_T0 + 5 * SFX_HOUR);
    CHECK_EQ_I64(t, g_v[0].pay_cents, 7000);
    CHECK_EQ_I64(t, g_v[2].pay_cents, 6500);
}

static void t_the_freeze_drops_notes_of_keys_that_leave_the_view(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_BARMAN, 2, -60, 60)};
    shifts_note_t keep = sfx_note(12, SFX_BARMAN, 1, "keeps"), lose = sfx_note(12, SFX_HOST, 1, "goes");
    uint8_t id[CLUB_ID_BYTES];
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(12, SFX_T0 + SFX_HOUR, true));
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &keep, sizeof keep), 2);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &lose, sizeof lose), 2);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, g_w.staff.n_notes, 2);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0 + SFX_HOUR), 1);
    sfx_event_id(id, 12);
    CHECK_EQ_U64(t, g_w.staff.n_notes, 1);
    CHECK_EQ_U64(t, shifts_note(&g_w.staff, id, SFX_BARMAN, 1).len, 5);
    CHECK_EQ_U64(t, shifts_note(&g_w.staff, id, SFX_HOST, 1).len, 0);
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 12)->n_rows, 2);
}

static void t_the_freeze_counts_the_entries_it_still_has_room_for(ctest_t *t) {
    shifts_row_set_t rs;
    unsigned i;
    CHECK(t, world_with_old_defaults());
    memset(&rs, 0, sizeof rs);
    rs.row.position = SFX_DOOR;
    rs.row.slot = 1;
    rs.row.flags = SHIFTS_ROW_ADDED;
    for (i = 0; i < SHIFTS_EVENTS_CAP - 1; i++) {
        sfx_event_id(rs.event, 1000 + i);
        sfx_fold(&g_w.staff, SHIFTS_ROW_SET, &rs, sizeof rs);
    }
    CHECK(t, night(11, SFX_T0 - 2 * SFX_HOUR, true) && night(12, SFX_T0 - SFX_HOUR, true));
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 1);
    CHECK_EQ_U64(t, g_w.staff.n_unapplied, 0);
    CHECK(t, sfx_entry(&g_w.staff, 11) != NULL && sfx_entry(&g_w.staff, 12) == NULL);
    CHECK_EQ_U64(t, sfx_tick(&g_w, SFX_T0), 0);
}

static void t_a_tick_that_does_not_decode_emits_nothing(ctest_t *t) {
    club_tick_t tick = {SFX_T0, 1};
    ev_t e = sfx_ev(CLUB_TICK, &tick, sizeof tick);
    const void *slices[2] = {&g_w.staff, &g_w.cal};
    const void *partial[2] = {&g_w.staff, NULL};
    rx_emit_t emit = {g_out, 0, 2};
    CHECK(t, world_with_old_defaults());
    CHECK(t, night(11, SFX_T0 - SFX_HOUR, true));
    e.h.ver = 9;
    shifts_freeze_react(slices, &e, &emit);
    e = sfx_ev(CLUB_TICK, &tick, sizeof tick);
    shifts_freeze_react(partial, &e, &emit);
    shifts_freeze_react(NULL, &e, &emit);
    shifts_freeze_react(slices, &e, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
    emit.cap = 0;
    shifts_freeze_react(slices, &e, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    emit.cap = 2;
    shifts_freeze_react(slices, &e, &emit);
    CHECK_EQ_U64(t, emit.n, 1);
}

CTEST_SUITE("shifts_freeze",
    {"a_tick_freezes_only_started_events_of_the_last_31_days", t_a_tick_freezes_only_started_events_of_the_last_31_days},
    {"an_event_exactly_31_days_old_is_still_frozen", t_an_event_exactly_31_days_old_is_still_frozen},
    {"at_most_two_events_freeze_per_tick_in_start_order", t_at_most_two_events_freeze_per_tick_in_start_order},
    {"a_second_tick_for_a_frozen_event_emits_nothing", t_a_second_tick_for_a_frozen_event_emits_nothing},
    {"frozen_times_and_pay_stay_after_later_edits", t_frozen_times_and_pay_stay_after_later_edits},
    {"the_freeze_drops_notes_of_keys_that_leave_the_view", t_the_freeze_drops_notes_of_keys_that_leave_the_view},
    {"the_freeze_counts_the_entries_it_still_has_room_for", t_the_freeze_counts_the_entries_it_still_has_room_for},
    {"a_tick_that_does_not_decode_emits_nothing", t_a_tick_that_does_not_decode_emits_nothing})
