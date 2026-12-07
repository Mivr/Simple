#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/shared/money_venue/money_venue.h"

enum { MODEL_ROW_ADDED = 1, MODEL_ROW_TIMES_FIXED = 2, MODEL_ROW_PAY_FIXED = 4, MODEL_ROW_REMOVED = 8 };

void money_venue_model_calendar_apply(money_venue_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length);
void model_people_apply(money_venue_people *model, uint16_t kind, const unsigned char *payload, uint32_t length);
void model_roster_apply(money_venue_roster *model, uint16_t kind, const unsigned char *payload, uint32_t length);
void money_venue_model_set_time(int64_t time_us);
size_t money_venue_model_between(const money_venue_calendar *model, int64_t from_utc, int64_t to_utc);

#endif
