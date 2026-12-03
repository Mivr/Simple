#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_SRC_OUTSIDE_STATUS_GLUE_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_SRC_OUTSIDE_STATUS_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/shared/outside_status/outside_status.h"

void outside_status_status_on_icash_started(outside_status_status *state, const ev_head *head, const icash_started *event);
void outside_status_status_on_icash_ended(outside_status_status *state, const ev_head *head, const icash_ended *event);
void outside_status_status_on_d1_started(outside_status_status *state, const ev_head *head, const d1_started *event);
void outside_status_status_on_d1_ended(outside_status_status *state, const ev_head *head, const d1_ended *event);
void outside_status_status_on_viva_started(outside_status_status *state, const ev_head *head, const viva_started *event);
void outside_status_status_on_viva_ended(outside_status_status *state, const ev_head *head, const viva_ended *event);
void outside_status_status_on_signin_fetch_status(outside_status_status *state, const ev_head *head,
                                                  const signin_fetch_status *event);
void outside_status_status_on_rt_started(outside_status_status *state, const ev_head *head, const ev_started *event);

#endif
