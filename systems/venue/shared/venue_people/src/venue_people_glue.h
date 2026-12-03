#ifndef SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_SRC_VENUE_PEOPLE_GLUE_H
#define SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_SRC_VENUE_PEOPLE_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_people/venue_people.h"

void venue_people_people_on_added(venue_people_people *state, const ev_head *head, const people_added *event, ev_bytes tail);
void venue_people_people_on_named(venue_people_people *state, const ev_head *head, const people_named *event, ev_bytes tail);
void venue_people_people_on_email_set(venue_people_people *state, const ev_head *head, const people_email_set *event,
                                      ev_bytes tail);
void venue_people_people_on_removed(venue_people_people *state, const ev_head *head, const people_removed *event);
void venue_people_people_on_rejected(venue_people_people *state, const ev_head *head, const people_rejected *event);

#endif
