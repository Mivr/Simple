#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_SRC_VENUE_CALENDAR_PART_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_SRC_VENUE_CALENDAR_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { VENUE_CALENDAR_NOT_FOUND = VENUE_CALENDAR_EVENTS_CAP, VENUE_CALENDAR_SERIES_NOT_FOUND = VENUE_CALENDAR_SERIES_CAP };

uint32_t venue_calendar_find_event(const venue_calendar_calendar *calendar, const uint8_t *identity);
uint32_t venue_calendar_find_series(const venue_calendar_calendar *calendar, const uint8_t *identity);
bool venue_calendar_id_is_zero(const uint8_t *identity);
bool venue_calendar_has_core(const venue_calendar_entry *entry);
void venue_calendar_count_unapplied(venue_calendar_calendar *calendar);
size_t venue_calendar_insert_by_start(const venue_calendar_entry *entry, const venue_calendar_entry **out, size_t count,
                                      size_t cap);
venue_calendar_entry *venue_calendar_entry_or_new(venue_calendar_calendar *calendar, const uint8_t *identity);
bool venue_calendar_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail);
void venue_calendar_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes);

#endif
