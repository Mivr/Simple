#include "systems/club/base/hub/src/hub_internal.h"

static bool ready(const hub_t *h) {
    return h != NULL && h->ready_;
}

static hub_rc_t admit(const hub_t *h, const ev_t *e, bool want_fact) {
    uint16_t row = hub_row(h, e->h.type);
    if (row == HUB_NO_ROW) return HUB_E_TYPE;
    if ((h->types_[row].cls == EV_DURABLE) != want_fact) return HUB_E_KIND;
    return HUB_OK;
}

static bool instant(hub_t *h, const ev_t *e) {
    return rx_push(&h->rx_, e) && rx_step(&h->rx_, &h->fx_);
}

static size_t gather_facts(hub_t *h) {
    size_t i, n = 0;
    for (i = 0; i < h->fx_.n; i++) {
        if (!hub_is_fact(h, h->fx_.ev[i].h.type)) continue;
        h->facts_[n] = h->fx_.ev[i];
        n++;
    }
    return n;
}

static size_t deliver_signals(const hub_t *h, const hub_out_t *out) {
    size_t i, n = 0;
    for (i = 0; i < h->fx_.n; i++) {
        ev_t signal;
        if (hub_is_fact(h, h->fx_.ev[i].h.type)) continue;
        signal = h->fx_.ev[i];
        out->signal(out->ctx, &signal);
        n++;
    }
    return n;
}

static hub_rc_t deliver(hub_t *h, const hub_out_t *out, hub_ran_t *ran) {
    size_t facts = gather_facts(h);
    bool stored = facts == 0 || out->facts(out->ctx, h->facts_, facts);
    size_t signals = stored ? deliver_signals(h, out) : 0;
    if (ran != NULL) *ran = (hub_ran_t){(uint8_t)facts, (uint8_t)signals, h->fx_.flags, 0};
    if (!stored) return HUB_E_SINK;
    return h->fx_.flags != 0 ? HUB_E_FAULT : HUB_OK;
}

hub_rc_t hub_run(hub_t *h, const ev_t *input, const hub_out_t *out, hub_ran_t *ran) {
    hub_rc_t rc;
    if (ran != NULL) *ran = (hub_ran_t){0, 0, 0, 0};
    if (!ready(h)) return HUB_E_NOT_READY;
    if (input == NULL || out == NULL || out->facts == NULL || out->signal == NULL) return HUB_E_ARG;
    rc = admit(h, input, false);
    if (rc != HUB_OK) return rc;
    if (!instant(h, input)) return HUB_E_RUNTIME;
    return deliver(h, out, ran);
}

hub_rc_t hub_replay(hub_t *h, const ev_t *fact) {
    hub_rc_t rc;
    if (!ready(h)) return HUB_E_NOT_READY;
    if (fact == NULL) return HUB_E_ARG;
    rc = admit(h, fact, true);
    if (rc != HUB_OK) return rc;
    return instant(h, fact) ? HUB_OK : HUB_E_RUNTIME;
}

const ev_type_t *hub_type(const hub_t *h, uint16_t type) {
    uint16_t row;
    if (!ready(h)) return NULL;
    row = hub_row(h, type);
    return row == HUB_NO_ROW ? NULL : &h->types_[row];
}

static const rx_slice_t *slice_of(const hub_t *h, uint8_t slice) {
    if (!ready(h) || slice >= CLUB_SLICE_IDS || h->dense_[slice] == HUB_NO_DENSE) return NULL;
    return &h->slices_[h->dense_[slice]];
}

const void *hub_slice(const hub_t *h, uint8_t slice) {
    const rx_slice_t *s = slice_of(h, slice);
    return s == NULL ? NULL : s->mem;
}

size_t hub_slice_bytes(const hub_t *h, uint8_t slice) {
    const rx_slice_t *s = slice_of(h, slice);
    return s == NULL ? 0 : s->size;
}

static const void *slice_for_tools(void *ctx, uint8_t slice) {
    return hub_slice(ctx, slice);
}

club_slices_t hub_slices(hub_t *h) {
    return (club_slices_t){h, slice_for_tools};
}
