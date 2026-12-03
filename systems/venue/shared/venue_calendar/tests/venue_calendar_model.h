#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_MODEL_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"

void model_apply(venue_calendar_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length);
bool model_in_ranges(uint16_t kind, const unsigned char *payload);
void model_fill(venue_calendar_calendar *calendar, unsigned events, unsigned series);
size_t model_between(const venue_calendar_calendar *calendar, int64_t from_utc, int64_t to_utc);
size_t model_upcoming(const venue_calendar_calendar *calendar, int64_t now_utc, uint8_t brand);
size_t model_series_upcoming(const venue_calendar_calendar *calendar, const uint8_t series[16], int64_t now_utc);
size_t model_series_count(const venue_calendar_calendar *calendar);

#endif
