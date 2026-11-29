#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static bool follower(const shifttool_call_t *c, const cal_entry_t *x, const uint8_t *series, shifts_event_t *ev) {
    uint8_t of[CLUB_ID_BYTES];
    int64_t until = c->now + (int64_t)SHIFTTOOL_FOLLOW_DAYS * SHIFTTOOL_DAY_S;
    if (x->core.brand == 0 || x->core.start_utc < c->now || x->core.start_utc >= until) return false;
    if (!cal_event_series(c->cal, x->core.id, of) || memcmp(of, series, CLUB_ID_BYTES) != 0) return false;
    return shifts_event(c->staff, c->cal, x->core.id, ev) && ev->state == SHIFTS_STATE_PLANNED;
}

static size_t kept_of(shifttool_call_t *c, const shifts_event_t *ev) {
    size_t n = shifttool_view(c, ev), i, k = 0;
    for (i = 0; i < n; i++) k += c->ctx->view[i].source == SHIFTS_KEPT ? 1u : 0u;
    return k;
}

static void put_kept_line(shifttool_call_t *c, const shifts_event_t *ev, const shifts_shift_t *x) {
    shifttool_put(c->text, "  ");
    shifttool_put_day(c->text, eutime_night(ev->start_utc, CLUB_UTC_OFFSET_S));
    shifttool_put(c->text, " | ");
    shifttool_put_ename(c, ev);
    shifttool_put(c->text, " | event ");
    shifttool_put_uuid(c->text, ev->id);
    shifttool_put(c->text, " | ");
    shifttool_put_key(c, x->position, x->slot);
    shifttool_put(c->text, " | ");
    shifttool_put_who(c, x->person);
    core_buf_put_char(c->text, '\n');
}

static size_t put_kept_of(shifttool_call_t *c, const shifts_event_t *ev, bool *cut) {
    size_t n = shifttool_view(c, ev), i, shown = 0;
    for (i = 0; i < n && !*cut; i++) {
        size_t mark = core_buf_len(c->text);
        if (c->ctx->view[i].source != SHIFTS_KEPT) continue;
        put_kept_line(c, ev, &c->ctx->view[i]);
        *cut = !shifttool_fits(c);
        if (*cut) core_buf_truncate(c->text, mark);
        shown += *cut ? 0u : 1u;
    }
    return shown;
}

static size_t count_followers(shifttool_call_t *c, const uint8_t *series, size_t n, size_t *kept) {
    size_t f = 0, i;
    shifts_event_t ev;
    *kept = 0;
    for (i = 0; i < n; i++) {
        if (!follower(c, c->ctx->found[i], series, &ev)) continue;
        f++;
        *kept += kept_of(c, &ev);
    }
    return f;
}

static size_t put_all_kept(shifttool_call_t *c, const uint8_t *series, size_t n) {
    size_t shown = 0, i;
    bool cut = false;
    shifts_event_t ev;
    shifttool_line(c, "Kept outside the set:");
    for (i = 0; i < n && !cut; i++) {
        if (follower(c, c->ctx->found[i], series, &ev)) shown += put_kept_of(c, &ev, &cut);
    }
    return shown;
}

void shifttool_put_followers(shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]) {
    int64_t until = c->now + (int64_t)SHIFTTOOL_FOLLOW_DAYS * SHIFTTOOL_DAY_S;
    size_t n = cal_events_between(c->cal, c->now, until, c->ctx->found, SHIFTS_RANGE_CAP), kept = 0, shown;
    size_t f = count_followers(c, series, n, &kept);
    core_buf_put_u64(c->text, f);
    shifttool_line(c, f == 1 ? " planned event of this series follows it." : " planned events of this series follow it.");
    if (kept == 0) return;
    shown = put_all_kept(c, series, n);
    if (shown == kept) return;
    shifttool_put(c->text, "More not shown: ");
    shifttool_put_count(c->text, kept - shown, "kept shift", "kept shifts");
    shifttool_line(c, "; list_shifts with from_date and to_date shows them.");
}
