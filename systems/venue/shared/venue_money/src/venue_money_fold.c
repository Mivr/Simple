#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/shared/venue_money/src/venue_money_glue.h"
#include "systems/venue/shared/venue_money/src/venue_money_part.h"

static bool figures_fit(const money_sales_night_figures *event, ev_bytes tail) {
    if (event->night < VENUE_MONEY_NIGHT_MIN || event->night > VENUE_MONEY_NIGHT_MAX) return false;
    if (event->hours != MONEY_FIGURE_HOURS) return false;
    return tail.len == MONEY_FIGURE_HOURS * sizeof(venue_money_hour);
}

static void store_night(venue_money_night *record, const money_sales_night_figures *event, ev_bytes tail) {
    memset(record, 0, sizeof *record);
    record->night = event->night;
    record->source = event->source;
    record->final = event->final;
    for (size_t lane = 0; lane < VENUE_MONEY_LANES; lane++) {
        memcpy(record->hours[lane], tail.bytes + lane * sizeof record->hours[lane], sizeof record->hours[lane]);
    }
}

static venue_money_night *slot_for(venue_money_money *state, int32_t night) {
    uint32_t used = venue_money_night_count(state);
    uint32_t position = venue_money_night_lower(state, night);
    if (position < used && state->night[position].night == night) return &state->night[position];
    if (used >= VENUE_MONEY_NIGHTS_CAP) return NULL;
    memmove(&state->night[position + 1u], &state->night[position], (size_t)(used - position) * sizeof state->night[0]);
    state->n_nights = used + 1u;
    return &state->night[position];
}

void venue_money_money_on_night_figures(venue_money_money *state, const ev_head *head,
                                        const money_sales_night_figures *event, ev_bytes tail) {
    venue_money_night *record;
    (void)head;
    if (!figures_fit(event, tail)) {
        venue_money_count_unapplied(state);
        return;
    }
    record = slot_for(state, event->night);
    if (record == NULL) {
        venue_money_count_unapplied(state);
        return;
    }
    store_night(record, event, tail);
}

static bool device_fits(const venue_money_money *state, const books_fiscal_device_set *event) {
    if (event->device == 0 || event->device > VENUE_MONEY_DEVICES_CAP) return false;
    if (event->device > venue_money_device_count(state) + 1u) return false;
    if (event->serial_len > VENUE_MONEY_SERIAL_MAX || event->memory_len > VENUE_MONEY_MEMORY_MAX) return false;
    return event->label_len <= VENUE_MONEY_LABEL_MAX;
}

void venue_money_money_on_device_set(venue_money_money *state, const ev_head *head, const books_fiscal_device_set *event) {
    uint32_t used = venue_money_device_count(state);
    (void)head;
    if (!device_fits(state, event)) {
        venue_money_count_unapplied(state);
        return;
    }
    state->device[event->device - 1u] = *event;
    memset(state->device[event->device - 1u].reserved, 0, sizeof state->device[0].reserved);
    if (event->device > used) state->n_devices = event->device;
}
