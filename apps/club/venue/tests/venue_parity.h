#ifndef APPS_CLUB_VENUE_TESTS_VENUE_PARITY_H
#define APPS_CLUB_VENUE_TESTS_VENUE_PARITY_H

#include <stdbool.h>

#include "apps/club/venue/club_venue.h"

typedef enum { PARITY_SAME_REFUSED = 0, PARITY_SAME_VALUE, PARITY_SAME_UNCONFIGURED, PARITY_DIFFERENT } venue_parity_verdict;

venue_parity_verdict venue_parity_tills(const core_str_t values[CLUB_VENUE_ICASH_KEYS]);
venue_parity_verdict venue_parity_viva(core_str_t terminals, core_str_t from);
venue_parity_verdict venue_parity_brands(const core_str_t values[CLUB_VENUE_BRAND_KEYS]);

#endif
