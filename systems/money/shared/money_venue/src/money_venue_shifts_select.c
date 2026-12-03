#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static const money_venue_position *held_position(const money_venue_roster *roster, uint8_t number) {
    if (number == 0 || number > MONEY_VENUE_POSITIONS_CAP) return NULL;
    return roster->position[number - 1u].number == number ? &roster->position[number - 1u] : NULL;
}

const money_venue_position *money_venue_position_of(const money_venue_venue *state, uint8_t number) {
    return state == NULL ? NULL : held_position(&state->roster, number);
}

int32_t money_venue_shifts_position_pay(const money_venue_roster *roster, uint8_t number) {
    const money_venue_position *position = held_position(roster, number);
    return position == NULL ? MONEY_VENUE_NO_PAY : position->pay_cents;
}

const money_venue_defaults *money_venue_defaults_of(const money_venue_venue *state, const uint8_t series[16]) {
    uint32_t index;
    if (state == NULL || series == NULL) return NULL;
    index = money_venue_shifts_series_at(&state->roster, series);
    return index == MONEY_VENUE_NOT_FOUND ? NULL : &state->roster.series[index];
}
