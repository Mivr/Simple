#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

void money_venue_shifts_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

void money_venue_shifts_count_down(uint32_t *counter) {
    if (*counter > 0) (*counter)--;
}

void money_venue_apply_position_set(money_venue_roster *state, const staff_position *event) {
    money_venue_position *held;
    if (event->position == 0 || event->position > MONEY_VENUE_POSITIONS_CAP) {
        money_venue_shifts_count_up(&state->n_unapplied);
        return;
    }
    held = &state->position[event->position - 1u];
    memset(held, 0, sizeof *held);
    held->number = event->position;
    held->pay_cents = event->pay_cents;
    memcpy(held->name, event->name, sizeof held->name);
}
