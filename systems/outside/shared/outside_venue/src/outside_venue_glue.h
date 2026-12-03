#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_SRC_OUTSIDE_VENUE_GLUE_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_SRC_OUTSIDE_VENUE_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"

void outside_venue_venue_on_calendar_event_set(outside_venue_venue *state, const ev_head *head, const calendar_event_set *event);
void outside_venue_venue_on_calendar_event_named(outside_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void outside_venue_venue_on_calendar_event_slugged(outside_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void outside_venue_venue_on_calendar_event_removed(outside_venue_venue *state, const ev_head *head, const calendar_drop_event *event);
void outside_venue_venue_on_calendar_event_series_set(outside_venue_venue *state, const ev_head *head, const calendar_put_event_series *event);
void outside_venue_venue_on_calendar_series_set(outside_venue_venue *state, const ev_head *head, const calendar_put_series *event, ev_bytes tail);
void outside_venue_venue_on_calendar_series_removed(outside_venue_venue *state, const ev_head *head, const calendar_drop_series *event);
void outside_venue_venue_on_reservations_requested(outside_venue_venue *state, const ev_head *head, const reservations_requested *event, ev_bytes tail);
void outside_venue_venue_on_reservations_applied(outside_venue_venue *state, const ev_head *head, const reservations_outcome *event);
void outside_venue_venue_on_reservations_failed(outside_venue_venue *state, const ev_head *head, const reservations_outcome *event);
void outside_venue_venue_on_reservations_change_forgotten(outside_venue_venue *state, const ev_head *head, const reservations_forgotten *event);
void outside_venue_venue_on_reservations_set(outside_venue_venue *state, const ev_head *head, const reservations_core *event, ev_bytes tail);
void outside_venue_venue_on_reservations_removed(outside_venue_venue *state, const ev_head *head, const reservations_removal *event);

#endif
