#ifndef SYSTEMS_VENUE_SHARED_VENUE_MONEY_SRC_VENUE_MONEY_PART_H
#define SYSTEMS_VENUE_SHARED_VENUE_MONEY_SRC_VENUE_MONEY_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/shared/venue_money/venue_money.h"

uint32_t venue_money_night_lower(const venue_money_money *state, int32_t night);
void venue_money_count_unapplied(venue_money_money *state);

#endif
