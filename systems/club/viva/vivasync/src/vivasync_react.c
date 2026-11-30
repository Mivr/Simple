#include <string.h>

#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/viva/vivasync/src/vivasync_internal.h"

static const char viva_failing_title[] = "Viva sync failing";

const ev_type_t *viva_root_row(uint16_t type_id) {
    size_t index;
    for (index = 0; index < club_root_n_types; index++) {
        if (club_root_types[index].id == type_id) return &club_root_types[index];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = viva_type(type);
    return row != NULL ? row : viva_root_row(type);
}

void viva_emit_event(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void viva_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    if (!ev_put(&event, row_of(type), payload, bytes)) return;
    viva_emit_event(out, input, &event);
}

static void emit_given_up(const viva_slice_t *sync, int64_t now, const ev_t *input, rx_emit_t *out) {
    viva_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.op = sync->op;
    ended.note = VIVA_NOTE_GIVEN_UP;
    ended.outcome = CLUB_NET_TIMEOUT;
    ended.now_utc = now;
    viva_emit(out, input, VIVA_ENDED, &ended, sizeof ended);
}

static void emit_call(const viva_started_t *started, const ev_t *input, rx_emit_t *out) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = started->call;
    wanted.op = started->op;
    wanted.adapter = CLUB_ADAPTER_VIVA;
    wanted.deadline_ms = VIVA_DEADLINE_MS;
    memcpy(wanted.arg, &started->arg, sizeof wanted.arg);
    viva_emit(out, input, VIVA_STARTED, started, sizeof *started);
    viva_emit(out, input, CLUB_NET_WANTED, &wanted, sizeof wanted);
}

static void react_clock(const void *const *slices, const ev_t *input, rx_emit_t *out) {
    const viva_slice_t *sync = slices[VIVA_READ_SYNC];
    viva_started_t started;
    club_tick_t tick;
    if (!ev_get(input, viva_root_row(CLUB_TICK), &tick, sizeof tick) || tick.now_utc <= 0) return;
    if (sync->op != VIVA_OP_NONE) {
        if (tick.now_utc >= sync->started_utc + VIVA_GIVE_UP_S) emit_given_up(sync, tick.now_utc, input, out);
        return;
    }
    if (viva_pick(sync, slices[VIVA_READ_CARDPAY], slices[VIVA_READ_WALLET], slices[VIVA_READ_CALENDAR], tick.now_utc,
                  &started)) {
        emit_call(&started, input, out);
    }
}

static bool sync_would_change(const viva_slice_t *sync) {
    if (sync->pass_wanted == 0 || sync->wallets_wanted == 0) return true;
    if (sync->beneficiaries_wanted == 0 || sync->account_wanted == 0) return true;
    if (sync->retry_at_utc > 0 && sync->last_outcome != CLUB_NET_LIMITED) return true;
    return sync->config_retry_utc > 0 || sync->account_off != 0;
}

static void react_sync_now(const viva_slice_t *sync, const ev_t *input, rx_emit_t *out) {
    viva_sync_requested_t requested;
    club_sync_now_t now;
    if (!ev_get(input, viva_root_row(CLUB_SYNC_NOW), &now, sizeof now)) return;
    if (now.adapter != CLUB_ADAPTER_VIVA || !sync_would_change(sync)) return;
    memset(&requested, 0, sizeof requested);
    viva_emit(out, input, VIVA_SYNC_REQUESTED, &requested, sizeof requested);
}

void viva_react_tick(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || slices[VIVA_READ_SYNC] == NULL || event == NULL || out == NULL) return;
    if (event->h.type == CLUB_TICK) react_clock(slices, event, out);
    if (event->h.type == CLUB_SYNC_NOW) react_sync_now(slices[VIVA_READ_SYNC], event, out);
}

static bool is_build_refusal(const club_net_done_t *done) {
    uint8_t zero[CLUB_NET_DONE_ARG_BYTES];
    memset(zero, 0, sizeof zero);
    if (done->outcome == CLUB_NET_NOT_CONFIGURED) return true;
    return done->outcome == CLUB_NET_REFUSED && done->http_status == 0 && memcmp(done->arg, zero, sizeof zero) == 0;
}

static uint8_t note_of(uint16_t operation, const club_net_done_t *done) {
    if (!is_build_refusal(done)) return VIVA_NOTE_NONE;
    if (operation >= VIVA_OP_SALES && operation <= VIVA_OP_BENEFICIARIES) return VIVA_NOTE_NOT_CONFIGURED;
    if (operation == VIVA_OP_ACCOUNT_TXNS) return VIVA_NOTE_ACCOUNT_OFF;
    return VIVA_NOTE_NONE;
}

static void emit_ended(const club_net_done_t *done, uint8_t note, const ev_t *input, rx_emit_t *out) {
    viva_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = done->call;
    ended.op = done->op;
    ended.note = note;
    ended.outcome = done->outcome;
    ended.http_status = done->http_status;
    ended.retry_after_s = done->retry_after_s;
    ended.commands = done->commands;
    ended.now_utc = done->now_utc;
    memcpy(&ended.done, done->arg, sizeof ended.done);
    viva_emit(out, input, VIVA_ENDED, &ended, sizeof ended);
}

static void raise_if_due(const viva_slice_t *sync, const notify_slice_t *notify, const club_net_done_t *done,
                         const ev_t *input, rx_emit_t *out) {
    uint8_t subject[CLUB_ID_BYTES];
    ev_t raise;
    if (notify == NULL || done->now_utc <= 0 || done->now_utc > (int64_t)UINT32_MAX) return;
    if (!viva_failing_due(sync, done->now_utc)) return;
    viva_failing_subject(sync->failing_since_utc, subject);
    if (notify_raised(notify, NOTIFY_KIND_ADAPTER_FAILING, subject)) return;
    if (!notify_raise_make(&raise, NOTIFY_KIND_ADAPTER_FAILING, 0, (uint32_t)done->now_utc, subject, 0,
                           core_str_from_cstr(viva_failing_title))) {
        return;
    }
    viva_emit_event(out, input, &raise);
}

void viva_react_done(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    const viva_slice_t *sync;
    club_net_done_t done;
    uint8_t note;
    if (slices == NULL || slices[VIVA_READ_SYNC] == NULL || event == NULL || out == NULL) return;
    sync = slices[VIVA_READ_SYNC];
    if (!ev_get(event, viva_root_row(CLUB_NET_DONE), &done, sizeof done)) return;
    if (done.adapter != CLUB_ADAPTER_VIVA || sync->op == VIVA_OP_NONE || done.call != sync->call) return;
    note = note_of(sync->op, &done);
    emit_ended(&done, note, event, out);
    if (done.outcome != CLUB_NET_OK && note == VIVA_NOTE_NONE) {
        raise_if_due(sync, slices[VIVA_READ_NOTIFY], &done, event, out);
    }
}
