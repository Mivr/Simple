#include "systems/club/staff/shifts/tests/sfx.h"

int64_t sfx_start(unsigned event) {
    return SFX_T0 + (int64_t)event * SFX_DAY;
}

bool sfx_scene(sfx_world_t *w) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 2, -60, 60), sfx_line(SFX_HOST, 1, -30, 0)};
    bool ok;
    sfx_reset(w);
    ok = sfx_positions(w) && sfx_calendar_series(w, 3, "Velvet Nights");
    ok = ok && sfx_defaults(w, 3, l, 2, SFX_T0) == 2 && w->staff.n_rejected == 0;
    ok = ok && sfx_calendar_event(w, 1, sfx_start(1), sfx_start(1) + 7 * SFX_HOUR) && sfx_calendar_link(w, 1, 3);
    ok = ok && sfx_calendar_event(w, 2, sfx_start(2), sfx_start(2) + 4 * SFX_HOUR);
    ok = ok && sfx_person(w, "Alex Example", "alex@example.test") == SFX_ALEX;
    ok = ok && sfx_person(w, "Sam Sample", "sam@example.test") == SFX_SAM;
    ok = ok && sfx_person(w, "Kim Sample", "kim@example.test") == SFX_KIM;
    ok = ok && sfx_person(w, "Jo Placeholder", "jo@example.test") == SFX_JO && sfx_person_removed(w, SFX_JO);
    return ok;
}
