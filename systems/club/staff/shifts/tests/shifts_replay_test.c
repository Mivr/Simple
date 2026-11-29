#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_slice_t g_again;

static unsigned frozen_in_log(void) {
    unsigned n = 0, i;
    for (i = 0; i < g_w.n_log; i++) n += g_w.log[i].h.type == SHIFTS_EVENT_FROZEN ? 1u : 0u;
    return n;
}

static unsigned before_the_first_night(void) {
    shifts_note_t n = sfx_note(1, SFX_HOST, 1, "brings the guest list");
    unsigned k = 0;
    k += sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX) + sfx_assign(&g_w, 1, SFX_BARMAN, 2, SFX_SAM);
    k += sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n);
    k += sfx_add(&g_w, 1, SFX_DJ, SFX_KIM) + sfx_add(&g_w, 2, SFX_DOOR, SFX_ALEX) + sfx_add(&g_w, 2, SFX_DOOR, 0);
    k += sfx_remove(&g_w, 2, SFX_DOOR, 2) + sfx_assign(&g_w, 1, SFX_HOST, 1, SFX_JO);
    return k;
}

static unsigned across_the_nights(void) {
    shifts_line_t l[2] = {sfx_line(SFX_HOST, 2, -45, 15), sfx_line(SFX_DOOR, 1, 0, 0)};
    shifts_position_t p = sfx_position(SFX_HOST, "host", 6900);
    unsigned k = 0;
    k += sfx_tick(&g_w, sfx_start(1) - 1) + sfx_tick(&g_w, sfx_start(1) + 30);
    k += sfx_defaults(&g_w, 3, l, 2, sfx_start(1) + 60) + sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p);
    k += sfx_assign(&g_w, 3, SFX_HOST, 2, SFX_SAM) + sfx_remove(&g_w, 3, SFX_DOOR, 1);
    k += sfx_unassign(&g_w, 1, SFX_BARMAN, 2) + sfx_tick(&g_w, sfx_start(2) + 5);
    k += sfx_tick(&g_w, sfx_start(3) + 7) + sfx_tick(&g_w, sfx_start(3) + 8);
    return k;
}

static void t_replaying_the_facts_of_commands_and_ticks_gives_identical_bytes(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, sfx_calendar_event(&g_w, 3, sfx_start(3), sfx_start(3) + 6 * SFX_HOUR) && sfx_calendar_link(&g_w, 3, 3));
    CHECK(t, before_the_first_night() >= 8);
    CHECK(t, sfx_calendar_drop(&g_w, 2));
    CHECK(t, across_the_nights() >= 8);
    CHECK_EQ_U64(t, frozen_in_log(), 2);
    CHECK(t, sfx_calendar_event(&g_w, 1, sfx_start(4), sfx_start(4) + SFX_HOUR));
    CHECK(t, sfx_calendar_drop(&g_w, 3));
    CHECK(t, g_w.staff.n_rejected >= 1 && g_w.staff.n_events == 3 && g_w.staff.n_notes == 1);
    sfx_replay(&g_w, &g_again);
    CHECK_EQ_MEM(t, &g_again, sizeof g_again, &g_w.staff, sizeof g_w.staff);
}

static void t_the_replayed_slice_does_not_depend_on_tick_times(ctest_t *t) {
    unsigned frozen, i;
    CHECK(t, sfx_scene(&g_w));
    CHECK(t, before_the_first_night() >= 8);
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(1) + 3 * SFX_HOUR), 1);
    CHECK_EQ_U64(t, sfx_tick(&g_w, sfx_start(2) + 29 * SFX_DAY), 1);
    frozen = frozen_in_log();
    for (i = 0; i < g_w.n_log; i++) g_w.log[i].h.mono_ms = 0;
    sfx_replay(&g_w, &g_again);
    CHECK_EQ_U64(t, frozen, 2);
    CHECK_EQ_MEM(t, &g_again, sizeof g_again, &g_w.staff, sizeof g_w.staff);
    CHECK_EQ_I64(t, sfx_entry(&g_again, 2)->start_utc, sfx_start(2));
}

CTEST_SUITE("shifts_replay",
    {"replaying_the_facts_of_commands_and_ticks_gives_identical_bytes",
     t_replaying_the_facts_of_commands_and_ticks_gives_identical_bytes},
    {"the_replayed_slice_does_not_depend_on_tick_times", t_the_replayed_slice_does_not_depend_on_tick_times})
