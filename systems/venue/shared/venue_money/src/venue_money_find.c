#include "systems/venue/shared/venue_money/src/venue_money_part.h"

static uint32_t nights_used(const venue_money_money *state) {
    return state->n_nights < VENUE_MONEY_NIGHTS_CAP ? state->n_nights : VENUE_MONEY_NIGHTS_CAP;
}

uint32_t venue_money_night_lower(const venue_money_money *state, int32_t night) {
    uint32_t low = 0;
    uint32_t high = nights_used(state);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (state->night[middle].night < night) low = middle + 1u;
        else high = middle;
    }
    return low;
}

void venue_money_count_unapplied(venue_money_money *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

uint32_t venue_money_night_count(const venue_money_money *state) {
    return state == NULL ? 0 : nights_used(state);
}

uint32_t venue_money_device_count(const venue_money_money *state) {
    if (state == NULL) return 0;
    return state->n_devices < VENUE_MONEY_DEVICES_CAP ? state->n_devices : VENUE_MONEY_DEVICES_CAP;
}
