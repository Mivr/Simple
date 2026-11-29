#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_shift_t g_v[SHIFTS_PER_EVENT];
static shifts_event_t g_e[8];

static void t_view_orders_by_position_then_slot_with_times_and_pay(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_add(&g_w, 1, SFX_DJ, 0), 1);
    CHECK_EQ_U64(t, sfx_add(&g_w, 1, SFX_BARMAN, 0), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 5);
    CHECK_EQ_U64(t, g_v[0].position * 10u + g_v[0].slot, 11);
    CHECK_EQ_U64(t, g_v[1].position * 10u + g_v[1].slot, 12);
    CHECK_EQ_U64(t, g_v[2].position * 10u + g_v[2].slot, 13);
    CHECK_EQ_U64(t, g_v[3].position * 10u + g_v[3].slot, 21);
    CHECK_EQ_U64(t, g_v[4].position * 10u + g_v[4].slot, 41);
    CHECK_EQ_U64(t, g_v[0].source, SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_U64(t, g_v[2].source, SHIFTS_ADDED);
    CHECK_EQ_U64(t, g_v[2].flags, SHIFTS_ROW_ADDED);
    CHECK_EQ_I64(t, g_v[0].start_utc, sfx_start(1) - 3600);
    CHECK_EQ_I64(t, g_v[0].end_utc, sfx_start(1) + 8 * SFX_HOUR);
    CHECK_EQ_I64(t, g_v[3].start_utc, sfx_start(1) - 1800);
    CHECK_EQ_I64(t, g_v[0].pay_cents, 7000);
    CHECK_EQ_I64(t, g_v[4].pay_cents, SHIFTS_NO_PAY);
    CHECK_EQ_I64(t, g_v[4].start_utc, sfx_start(1));
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, 2), 2);
    CHECK_EQ_U64(t, g_v[1].slot, 2);
}

static void t_view_cuts_at_16_and_keeps_the_row_backed_shifts(ctest_t *t) {
    shifts_line_t many[1] = {sfx_line(SFX_BARMAN, 12, 0, 0)};
    unsigned i;
    CHECK(t, sfx_scene(&g_w));
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, sfx_add(&g_w, 1, SFX_DOOR, 0), 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 8);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 3, many, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), SHIFTS_PER_EVENT);
    CHECK_EQ_U64(t, g_v[10].position * 100u + g_v[10].slot, 111);
    CHECK_EQ_U64(t, g_v[11].position * 100u + g_v[11].slot, 301);
    CHECK_EQ_U64(t, g_v[15].position * 100u + g_v[15].slot, 305);
    CHECK_EQ_U64(t, sfx_add(&g_w, 1, SFX_DOOR, 0), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_FULL_EVENT);
}

static void t_event_tells_planned_started_and_orphan_apart(ctest_t *t) {
    shifts_event_t ev;
    uint8_t series[CLUB_ID_BYTES];
    CHECK(t, sfx_scene(&g_w));
    sfx_series_id(series, 3);
    CHECK(t, sfx_event(&g_w, 1, &ev));
    CHECK_EQ_U64(t, ev.state, SHIFTS_STATE_PLANNED);
    CHECK_EQ_MEM(t, ev.series, CLUB_ID_BYTES, series, CLUB_ID_BYTES);
    CHECK(t, ev.cal != NULL);
    CHECK_EQ_I64(t, ev.start_utc, sfx_start(1));
    CHECK(t, !sfx_event(&g_w, 9, &ev));
    CHECK(t, sfx_calendar_draft(&g_w, 8, "Draft Night"));
    CHECK(t, !sfx_event(&g_w, 8, &ev));
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, 0), 1);
    CHECK(t, sfx_calendar_drop(&g_w, 2));
    CHECK(t, sfx_event(&g_w, 2, &ev));
    CHECK_EQ_U64(t, ev.state, SHIFTS_STATE_ORPHAN);
    CHECK(t, ev.cal == NULL && ev.start_utc == 0 && ev.end_utc == 0);
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 60), 1);
    CHECK(t, sfx_calendar_event(&g_w, 1, sfx_start(1) + SFX_HOUR, sfx_start(1) + 9 * SFX_HOUR));
    CHECK(t, sfx_event(&g_w, 1, &ev));
    CHECK_EQ_U64(t, ev.state, SHIFTS_STATE_STARTED);
    CHECK_EQ_I64(t, ev.start_utc, sfx_start(1));
    CHECK_EQ_MEM(t, ev.series, CLUB_ID_BYTES, series, CLUB_ID_BYTES);
}

static void t_events_between_orders_by_start_then_id_and_counts_past_cap(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_event(&g_w, 5, sfx_start(1), sfx_start(1) + SFX_HOUR));
    CHECK(t, sfx_calendar_event(&g_w, 4, sfx_start(2), sfx_start(2) + SFX_HOUR));
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1), sfx_start(3), g_e, 8), 4);
    CHECK_EQ_U64(t, g_e[0].id[15], 1);
    CHECK_EQ_U64(t, g_e[1].id[15], 5);
    CHECK_EQ_U64(t, g_e[2].id[15], 2);
    CHECK_EQ_U64(t, g_e[3].id[15], 4);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1), sfx_start(3), g_e, 1), 4);
    CHECK_EQ_U64(t, g_e[0].id[15], 1);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1) + 1, sfx_start(2), g_e, 8), 0);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1) + 1, sfx_start(2) + 1, g_e, 8), 2);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, INT64_MIN, INT64_MAX, g_e, 8), 4);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(3), sfx_start(1), g_e, 8), 0);
}

static void t_events_between_scans_a_crowded_calendar_in_windows(ctest_t *t) {
    unsigned i;
    CHECK(t, sfx_scene(&g_w));
    for (i = 10; i < 50; i++) {
        int64_t at = sfx_start(3) + (int64_t)i * 600;
        CHECK(t, sfx_calendar_event(&g_w, i, at, at + 60));
    }
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(1), sfx_start(10), g_e, 8), 42);
    CHECK_EQ_U64(t, g_e[2].id[15], 10);
    CHECK_EQ_U64(t, g_e[7].id[15], 15);
    CHECK_EQ_U64(t, shifts_events_between(&g_w.staff, &g_w.cal, sfx_start(3), sfx_start(10), g_e, 8), 40);
}

static void t_default_series_orders_by_since_then_id(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_HOST, 1, 0, 0)};
    const shifts_series_t *out[4];
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_series(&g_w, 2, "Quiet Sundays") && sfx_calendar_series(&g_w, 1, "Late Lounge"));
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 2, l, 1, SFX_T0 - 10), 2);
    CHECK_EQ_U64(t, sfx_defaults(&g_w, 1, l, 1, SFX_T0), 2);
    CHECK_EQ_U64(t, shifts_default_series(&g_w.staff, out, 4), 3);
    CHECK_EQ_U64(t, out[0]->series[15], 2);
    CHECK_EQ_U64(t, out[1]->series[15], 1);
    CHECK_EQ_U64(t, out[2]->series[15], 3);
    CHECK_EQ_U64(t, shifts_default_series(&g_w.staff, out, 1), 3);
    CHECK_EQ_U64(t, out[0]->series[15], 2);
    CHECK_EQ_U64(t, shifts_default_series(&g_w.staff, NULL, 0), 3);
}

static void t_selectors_answer_null_input_with_nothing(ctest_t *t) {
    shifts_event_t ev;
    uint8_t id[CLUB_ID_BYTES] = {0};
    CHECK(t, sfx_scene(&g_w));
    memset(&ev, 0, sizeof ev);
    CHECK(t, shifts_position(NULL, 1) == NULL && shifts_position(&g_w.staff, 0) == NULL);
    CHECK(t, shifts_position(&g_w.staff, 33) == NULL && shifts_position(&g_w.staff, 9) == NULL);
    CHECK_EQ_U64(t, shifts_position_by_name(&g_w.staff, core_str_from_cstr("DooR")), SFX_DOOR);
    CHECK_EQ_U64(t, shifts_position_by_name(&g_w.staff, core_str_from_cstr("doors")), 0);
    CHECK_EQ_U64(t, shifts_position_by_name(NULL, core_str_from_cstr("door")), 0);
    CHECK(t, shifts_defaults(NULL, id) == NULL && shifts_defaults(&g_w.staff, NULL) == NULL);
    CHECK(t, !shifts_event(NULL, &g_w.cal, id, &ev) && !shifts_event(&g_w.staff, NULL, id, &ev));
    CHECK(t, !shifts_event(&g_w.staff, &g_w.cal, NULL, &ev) && !shifts_event(&g_w.staff, &g_w.cal, id, NULL));
    CHECK_EQ_U64(t, shifts_view(NULL, &ev, g_v, 4) + shifts_view(&g_w.staff, NULL, g_v, 4), 0);
    CHECK_EQ_U64(t, shifts_view(&g_w.staff, &ev, NULL, 4) + shifts_view(&g_w.staff, &ev, g_v, 0), 0);
    CHECK_EQ_U64(t, shifts_events_between(NULL, &g_w.cal, 0, 1, g_e, 1), 0);
    CHECK_EQ_U64(t, shifts_orphans(&g_w.staff, NULL, g_e, 1), 0);
    CHECK_EQ_U64(t, shifts_of_person(&g_w.staff, &g_w.cal, 0, INT64_MIN, INT64_MAX, NULL, 0), 0);
    CHECK(t, shifts_note(NULL, id, 1, 1).ptr == NULL && shifts_note(&g_w.staff, NULL, 1, 1).ptr == NULL);
    CHECK(t, !shifts_store_full(NULL) && !shifts_store_full(&g_w.staff));
}

CTEST_SUITE("shifts_select",
    {"view_orders_by_position_then_slot_with_times_and_pay", t_view_orders_by_position_then_slot_with_times_and_pay},
    {"view_cuts_at_16_and_keeps_the_row_backed_shifts", t_view_cuts_at_16_and_keeps_the_row_backed_shifts},
    {"event_tells_planned_started_and_orphan_apart", t_event_tells_planned_started_and_orphan_apart},
    {"events_between_orders_by_start_then_id_and_counts_past_cap",
     t_events_between_orders_by_start_then_id_and_counts_past_cap},
    {"events_between_scans_a_crowded_calendar_in_windows", t_events_between_scans_a_crowded_calendar_in_windows},
    {"default_series_orders_by_since_then_id", t_default_series_orders_by_since_then_id},
    {"selectors_answer_null_input_with_nothing", t_selectors_answer_null_input_with_nothing})
