#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const char *const k_my_names[] = {"offset"};
static const shifttool_names_t k_my = {k_my_names, 1};

static size_t append_orphan(shifttool_call_t *c, uint32_t person, const shifts_event_t *ev, size_t at) {
    size_t n = shifttool_view(c, ev), i, k = 0;
    for (i = 0; i < n; i++) {
        if (c->ctx->view[i].person != person) continue;
        if (at + k < SHIFTS_EVENTS_CAP) {
            c->ctx->mine[at + k].event = *ev;
            c->ctx->mine[at + k].shift = c->ctx->view[i];
        }
        k++;
    }
    return k;
}

static size_t collect_orphans(shifttool_call_t *c, uint32_t person, size_t at) {
    size_t k = 0;
    uint32_t i;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        const shifts_entry_t *e = &c->staff->event[i];
        shifts_event_t ev;
        if (e->state != SHIFTS_ENTRY_OPEN || !shifts_event(c->staff, c->cal, e->id, &ev)) continue;
        if (ev.state == SHIFTS_STATE_ORPHAN) k += append_orphan(c, person, &ev, at + k);
    }
    return k;
}

static size_t collect_nights(shifttool_call_t *c, uint32_t person, const shifttool_span_t *span) {
    int64_t from = eutime_night_start_utc(span->from, CLUB_UTC_OFFSET_S);
    int64_t to = eutime_night_start_utc(span->to + 1, CLUB_UTC_OFFSET_S);
    size_t n = shifts_of_person(c->staff, c->cal, person, from - SHIFTTOOL_DAY_S, to + SHIFTTOOL_DAY_S,
                                c->ctx->mine, SHIFTS_EVENTS_CAP);
    size_t kept = 0, i;
    for (i = 0; i < n && i < SHIFTS_EVENTS_CAP; i++) {
        int64_t start = c->ctx->mine[i].event.start_utc;
        if (start >= from && start < to) c->ctx->mine[kept++] = c->ctx->mine[i];
    }
    return kept;
}

static size_t collect_upcoming(shifttool_call_t *c, uint32_t person) {
    size_t n = shifts_of_person(c->staff, c->cal, person, c->now, INT64_MAX, c->ctx->mine, SHIFTS_EVENTS_CAP);
    c->n_first = n < SHIFTS_EVENTS_CAP ? n : SHIFTS_EVENTS_CAP;
    c->n_second = collect_orphans(c, person, c->n_first);
    return n;
}

static bool person_item(shifttool_call_t *c, size_t index) {
    if (index >= SHIFTS_EVENTS_CAP) return false;
    if (index >= c->n_first && !c->second_started) {
        c->second_started = true;
        core_buf_put_u64(c->text, c->n_second);
        shifttool_line(c, " more on events no longer in the calendar:");
    }
    shifttool_put_person_line(c, &c->ctx->mine[index]);
    return true;
}

static void put_title(shifttool_call_t *c, size_t n, uint32_t person, const shifttool_span_t *span) {
    core_buf_put_u64(c->text, n);
    shifttool_put(c->text, span->upcoming ? " upcoming" : "");
    shifttool_put(c->text, n == 1 ? " shift " : " shifts ");
    shifttool_put(c->text, span->word);
    core_buf_put_char(c->text, ' ');
    shifttool_put_who(c, person);
    if (!span->upcoming) {
        shifttool_put(c->text, span->one_night ? " on " : " from ");
        shifttool_put_day(c->text, span->from);
    }
    if (!span->upcoming && !span->one_night) {
        shifttool_put(c->text, " to ");
        shifttool_put_day(c->text, span->to);
    }
    shifttool_line(c, ".");
}

void shifttool_list_person(shifttool_call_t *c, uint32_t person, const shifttool_span_t *span) {
    size_t n, total, shown;
    c->n_second = 0;
    if (span->upcoming) {
        n = collect_upcoming(c, person);
    } else {
        n = collect_nights(c, person, span);
        c->n_first = n;
    }
    put_title(c, n, person, span);
    total = c->n_first + c->n_second;
    if (total > SHIFTS_EVENTS_CAP) total = SHIFTS_EVENTS_CAP;
    shown = shifttool_items(c, span->offset, total, person_item);
    if (span->offset < total) shifttool_more(c, total - span->offset - shown, "shifts", span->offset + shown);
    shifttool_put_warning(c);
}

bool shifttool_my_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    shifttool_span_t span = {true, false, 0, 0, "for", 0};
    if (!shifttool_begin(ctx, args, &k_my, text, is_error, &c)) return shifttool_done(&c);
    if (!shifttool_read_offset(&c, &span.offset)) return shifttool_done(&c);
    if (c.caller == 0) {
        shifttool_fail(&c, "you are not signed in as a person");
        return shifttool_done(&c);
    }
    shifttool_list_person(&c, c.caller, &span);
    return shifttool_done(&c);
}
