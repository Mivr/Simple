#ifndef SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_SRC_FRONT_PEOPLE_GLUE_H
#define SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_SRC_FRONT_PEOPLE_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/shared/front_people/front_people.h"

void front_people_people_on_added(front_people_people *state, const ev_head *head, const people_added *event, ev_bytes tail);
void front_people_people_on_named(front_people_people *state, const ev_head *head, const people_named *event, ev_bytes tail);
void front_people_people_on_email_set(front_people_people *state, const ev_head *head, const people_email_set *event,
                                      ev_bytes tail);
void front_people_people_on_removed(front_people_people *state, const ev_head *head, const people_removed *event);

#endif
