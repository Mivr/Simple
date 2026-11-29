#include <string.h>

#include "systems/club/base/hub/src/hub_internal.h"

enum { WEIGHT_OVER = RX_EFFECTS_CAP + 1, RANKS = 256 };

static uint8_t capped(size_t weight) {
    return (uint8_t)(weight > WEIGHT_OVER ? WEIGHT_OVER : weight);
}

static bool first_mention(const uint16_t *list, size_t i) {
    return !hub_lists(list, i, list[i]);
}

static size_t heaviest_emit(const hub_t *h, const rx_reactor_desc_t *r, const uint8_t *weight) {
    size_t i, most = 0;
    for (i = 0; i < r->n_emits; i++) {
        uint16_t row = hub_row(h, r->emits[i]);
        if (row != HUB_NO_ROW && weight[row] > most) most = weight[row];
    }
    return most;
}

static void add_reactor(const hub_t *h, const rx_reactor_desc_t *r, uint8_t *weight) {
    size_t i, own = capped((size_t)r->max_emit * (1u + heaviest_emit(h, r, weight)));
    for (i = 0; i < r->n_in; i++) {
        uint16_t row = hub_row(h, r->in[i]);
        if (row == HUB_NO_ROW || !first_mention(r->in, i)) continue;
        weight[row] = capped(weight[row] + own);
    }
}

static void weigh_types(const hub_t *h, uint8_t *weight) {
    unsigned rank = RANKS;
    size_t i;
    memset(weight, 0, HUB_MAX_TYPES);
    while (rank > 0) {
        rank--;
        for (i = 0; i < h->wiring_.n_reactors; i++) {
            if (h->reactors_[i].rank == rank) add_reactor(h, &h->reactors_[i], weight);
        }
    }
}

hub_rc_t hub_check_fanout(const hub_t *h, const hub_plan_t *p, hub_report_t *report) {
    uint8_t weight[HUB_MAX_TYPES];
    uint16_t row;
    weigh_types(h, weight);
    for (row = 0; row < h->wiring_.n_types; row++) {
        if (weight[row] > RX_EFFECTS_CAP) {
            report->wiring.type = h->types_[row].id;
            report->module = hub_row_owner(p, row);
            return HUB_E_FANOUT;
        }
    }
    return HUB_OK;
}
