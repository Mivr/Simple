#include <string.h>

#include "systems/club/icash/icashsync/src/icashsync_internal.h"

const ev_type_t *icash_root_row(uint16_t id) {
    size_t index;
    for (index = 0; index < club_root_n_types; index++) {
        if (club_root_types[index].id == id) return &club_root_types[index];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = icash_type(type);
    return row != NULL ? row : icash_root_row(type);
}

void icash_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    if (!ev_put(&event, row_of(type), payload, bytes)) return;
    event.h.corr = input->h.corr;
    event.h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

static void emit_counts_if_changed(const icash_slice_t *s, const pos_slice_t *catalog, const ev_t *input,
                                   rx_emit_t *out) {
    icash_counts_t counts;
    uint32_t category_waiting = 0, category_failed = 0;
    memset(&counts, 0, sizeof counts);
    pos_change_counts(catalog, &counts.waiting, &counts.failed);
    pos_category_change_counts(catalog, &category_waiting, &category_failed);
    counts.waiting = icash_add_saturating(counts.waiting, category_waiting);
    counts.failed = icash_add_saturating(counts.failed, category_failed);
    if (counts.waiting == s->waiting && counts.failed == s->failed) return;
    icash_emit(out, input, ICASH_COUNTS, &counts, sizeof counts);
}

static void emit_given_up(const icash_slice_t *s, int64_t now, const ev_t *input, rx_emit_t *out) {
    icash_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = s->call;
    ended.op = s->op;
    ended.note = ICASH_NOTE_GIVEN_UP;
    ended.outcome = CLUB_NET_TIMEOUT;
    ended.now_utc = now;
    icash_emit(out, input, ICASH_ENDED, &ended, sizeof ended);
}

static uint32_t deadline_of(uint16_t op) {
    return icash_is_list(op) ? (uint32_t)ICASH_DEADLINE_LIST_MS : (uint32_t)ICASH_DEADLINE_MS;
}

static void emit_call(const icash_started_t *started, const ev_t *input, rx_emit_t *out) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = started->call;
    wanted.op = started->op;
    wanted.adapter = CLUB_ADAPTER_ICASH;
    wanted.deadline_ms = deadline_of(started->op);
    memcpy(wanted.arg, &started->arg, sizeof wanted.arg);
    icash_emit(out, input, ICASH_STARTED, started, sizeof *started);
    icash_emit(out, input, CLUB_NET_WANTED, &wanted, sizeof wanted);
}

static void react_tick(const void *const *slices, const ev_t *input, rx_emit_t *out) {
    const icash_slice_t *s = slices[ICASH_READ_SYNC];
    icash_started_t started;
    club_tick_t tick;
    if (!ev_get(input, icash_root_row(CLUB_TICK), &tick, sizeof tick) || tick.now_utc <= 0) return;
    emit_counts_if_changed(s, slices[ICASH_READ_CATALOG], input, out);
    if (s->op != ICASH_OP_NONE) {
        if (tick.now_utc >= s->started_utc + ICASH_GIVE_UP_S) emit_given_up(s, tick.now_utc, input, out);
        return;
    }
    if (icash_pick(s, slices[ICASH_READ_CATALOG], slices[ICASH_READ_SALES], slices[ICASH_READ_CALENDAR],
                   tick.now_utc, &started)) {
        emit_call(&started, input, out);
    }
}

static bool sync_would_change(const icash_slice_t *s) {
    if (s->pull_wanted == 0 || s->pass_wanted == 0 || s->deleted_wanted == 0 || s->open_wanted == 0) return true;
    if (s->retry_at_utc > 0 && s->last_outcome != CLUB_NET_LIMITED) return true;
    return s->config_retry_utc > 0;
}

static void react_sync_now(const icash_slice_t *s, const ev_t *input, rx_emit_t *out) {
    icash_sync_requested_t requested;
    club_sync_now_t now;
    if (!ev_get(input, icash_root_row(CLUB_SYNC_NOW), &now, sizeof now)) return;
    if (now.adapter != CLUB_ADAPTER_ICASH || !sync_would_change(s)) return;
    memset(&requested, 0, sizeof requested);
    icash_emit(out, input, ICASH_SYNC_REQUESTED, &requested, sizeof requested);
}

static bool is_build_refusal(const club_net_done_t *done) {
    uint8_t zero[CLUB_NET_DONE_ARG_BYTES];
    memset(zero, 0, sizeof zero);
    return done->outcome == CLUB_NET_REFUSED && done->http_status == 0 && memcmp(done->arg, zero, sizeof zero) == 0;
}

static bool change_moved_on(const pos_slice_t *catalog, uint16_t op, const icash_arg_t *arg) {
    pos_change_info_t change;
    if (!pos_change_get(catalog, arg->id, &change)) return true;
    if (change.state != POS_STATE_WAITING || change.rev != arg->rev) return true;
    if (pos_group_is_local(change.group)) return true;
    return op == ICASH_OP_ADD ? change.pos_id != 0 : change.pos_id == 0;
}

static bool category_moved_on(const pos_slice_t *catalog, uint16_t op, const icash_arg_t *arg) {
    pos_category_push_t push;
    if (!pos_category_push(catalog, arg->id, &push)) return true;
    if (push.state != POS_STATE_WAITING || push.rev != arg->rev || !push.pushable) return true;
    if (op == ICASH_OP_GROUP_ADD) return push.kind != POS_CHANGE_ADD;
    return push.kind != POS_CHANGE_UPDATE || push.group != arg->group;
}

static bool push_moved_on(const pos_slice_t *catalog, uint16_t op, const icash_arg_t *arg) {
    if (icash_is_group_write(op)) return category_moved_on(catalog, op, arg);
    return change_moved_on(catalog, op, arg);
}

static uint8_t note_of(const icash_slice_t *s, const pos_slice_t *catalog, const club_net_done_t *done) {
    if (done->outcome == CLUB_NET_NOT_CONFIGURED) return ICASH_NOTE_NOT_CONFIGURED;
    if (!is_build_refusal(done)) return ICASH_NOTE_NONE;
    if (icash_is_write(s->op) && push_moved_on(catalog, s->op, &s->arg)) return ICASH_NOTE_STALE;
    return ICASH_NOTE_NOT_CONFIGURED;
}

static void react_done(const void *const *slices, const ev_t *input, rx_emit_t *out) {
    const icash_slice_t *s = slices[ICASH_READ_SYNC];
    club_net_done_t done;
    icash_ended_t ended;
    if (!ev_get(input, icash_root_row(CLUB_NET_DONE), &done, sizeof done)) return;
    if (done.adapter != CLUB_ADAPTER_ICASH || s->op == ICASH_OP_NONE || done.call != s->call) return;
    memset(&ended, 0, sizeof ended);
    ended.call = done.call;
    ended.op = done.op;
    ended.note = note_of(s, slices[ICASH_READ_CATALOG], &done);
    ended.outcome = done.outcome;
    ended.http_status = done.http_status;
    ended.retry_after_s = done.retry_after_s;
    ended.commands = done.commands;
    ended.now_utc = done.now_utc;
    memcpy(&ended.done, done.arg, sizeof ended.done);
    icash_emit(out, input, ICASH_ENDED, &ended, sizeof ended);
}

void icash_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || slices[ICASH_READ_SYNC] == NULL || event == NULL || out == NULL) return;
    switch (event->h.type) {
    case CLUB_TICK: react_tick(slices, event, out); break;
    case CLUB_SYNC_NOW: react_sync_now(slices[ICASH_READ_SYNC], event, out); break;
    case CLUB_NET_DONE: react_done(slices, event, out); break;
    case ICASH_LISTED: icash_react_listed(slices, event, out); break;
    default: break;
    }
}
