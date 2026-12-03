#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_SRC_VENUE_CALENDAR_GLUE_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_SRC_VENUE_CALENDAR_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

void venue_calendar_calendar_on_event_set(venue_calendar_calendar *state, const ev_head *head,
                                          const calendar_event_set *event);
void venue_calendar_calendar_on_event_named(venue_calendar_calendar *state, const ev_head *head,
                                            const calendar_put_name *event, ev_bytes tail);
void venue_calendar_calendar_on_event_slugged(venue_calendar_calendar *state, const ev_head *head,
                                              const calendar_put_name *event, ev_bytes tail);
void venue_calendar_calendar_on_brand_set(venue_calendar_calendar *state, const ev_head *head,
                                          const calendar_brand_set *event, ev_bytes tail);
void venue_calendar_calendar_on_event_removed(venue_calendar_calendar *state, const ev_head *head,
                                              const calendar_drop_event *event);
void venue_calendar_calendar_on_rejected(venue_calendar_calendar *state, const ev_head *head,
                                         const calendar_rejected *event);
void venue_calendar_calendar_on_event_series_set(venue_calendar_calendar *state, const ev_head *head,
                                                 const calendar_put_event_series *event);
void venue_calendar_calendar_on_series_set(venue_calendar_calendar *state, const ev_head *head,
                                           const calendar_put_series *event, ev_bytes tail);
void venue_calendar_calendar_on_series_removed(venue_calendar_calendar *state, const ev_head *head,
                                               const calendar_drop_series *event);

#endif
