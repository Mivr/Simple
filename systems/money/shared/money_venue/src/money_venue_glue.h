#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_SRC_MONEY_VENUE_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_SRC_MONEY_VENUE_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_venue/money_venue.h"

void money_venue_venue_on_calendar_event_set(money_venue_venue *state, const ev_head *head, const calendar_event_set *event);
void money_venue_venue_on_calendar_event_named(money_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void money_venue_venue_on_calendar_event_slugged(money_venue_venue *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void money_venue_venue_on_calendar_event_removed(money_venue_venue *state, const ev_head *head, const calendar_drop_event *event);
void money_venue_venue_on_calendar_event_series_set(money_venue_venue *state, const ev_head *head, const calendar_put_event_series *event);
void money_venue_venue_on_people_added(money_venue_venue *state, const ev_head *head, const people_added *event, ev_bytes tail);
void money_venue_venue_on_people_named(money_venue_venue *state, const ev_head *head, const people_named *event, ev_bytes tail);
void money_venue_venue_on_people_email_set(money_venue_venue *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void money_venue_venue_on_people_removed(money_venue_venue *state, const ev_head *head, const people_removed *event);
void money_venue_venue_on_shifts_position_set(money_venue_venue *state, const ev_head *head, const staff_position *event);
void money_venue_venue_on_shifts_defaults_set(money_venue_venue *state, const ev_head *head, const staff_defaults *event, ev_bytes tail);
void money_venue_venue_on_shifts_row_set(money_venue_venue *state, const ev_head *head, const staff_shift_row *event);
void money_venue_venue_on_shifts_row_dropped(money_venue_venue *state, const ev_head *head, const staff_row_drop *event);
void money_venue_venue_on_shifts_event_frozen(money_venue_venue *state, const ev_head *head, const staff_frozen *event);

#endif
