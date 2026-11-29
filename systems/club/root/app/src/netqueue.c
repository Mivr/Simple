#include <string.h>

#include "systems/club/root/app/src/internal.h"

_Static_assert(sizeof(club_net_wanted_t) == EV_PAYLOAD_BYTES, "a wanted call fills the payload");

static bool queued(const app_t *a, uint8_t adapter) {
    for (size_t i = 0; i < a->n_net_; i++) {
        if (a->net_queue_[i].adapter == adapter) {
            return true;
        }
    }
    return a->net_busy_ && a->net_busy_adapter_ == adapter;
}

static void note(app_t *a, uint8_t adapter) {
    if (a->n_notes_ < APP_NOTES_MAX) {
        a->notes_[a->n_notes_++] = adapter;
    }
}

static void refuse(app_t *a, const club_net_wanted_t *wanted) {
    note(a, wanted->adapter);
    if (a->n_refusals_ < APP_NET_REFUSALS_MAX) {
        a->refusals_[a->n_refusals_++] = *wanted;
    }
}

void app_net_signal(void *ctx, const ev_t *signal) {
    app_t *a = ctx;
    club_net_wanted_t wanted;
    size_t index = 0;
    if (signal->h.type != CLUB_NET_WANTED) {
        return;
    }
    memcpy(&wanted, signal->p.b, sizeof wanted);
    if (app_adapter_by_id(wanted.adapter, &index) == NULL || queued(a, wanted.adapter) ||
        a->n_net_ >= APP_ADAPTERS_MAX) {
        refuse(a, &wanted);
        return;
    }
    a->net_queue_[a->n_net_++] = wanted;
}

void app_net_reset(app_t *a) {
    a->n_net_ = 0;
    a->n_refusals_ = 0;
    a->n_notes_ = 0;
    a->net_busy_ = false;
    a->net_busy_adapter_ = 0;
    a->wrote_ = false;
}

bool app_net_pending(const app_t *a) {
    return a != NULL && a->open_ && !a->dead_ && (a->n_net_ > 0 || a->n_refusals_ > 0);
}

bool app_take_second_call(app_t *a, uint8_t *adapter) {
    if (a == NULL || adapter == NULL || a->n_notes_ == 0) {
        return false;
    }
    *adapter = a->notes_[0];
    memmove(a->notes_, a->notes_ + 1, a->n_notes_ - 1u);
    a->n_notes_--;
    return true;
}
