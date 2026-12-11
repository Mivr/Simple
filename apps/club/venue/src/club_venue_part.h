#ifndef APPS_CLUB_VENUE_SRC_CLUB_VENUE_PART_H
#define APPS_CLUB_VENUE_SRC_CLUB_VENUE_PART_H

#include <stddef.h>
#include <stdint.h>

#include "apps/club/venue/club_venue.h"

club_venue_rule club_venue_tip_parts(core_str_t text, icash_tills_set *tills);
uint8_t club_venue_length(size_t length);

#endif
