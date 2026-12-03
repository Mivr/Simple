#ifndef SYSTEMS_VENUE_SHARED_VENUE_MONEY_SRC_VENUE_MONEY_GLUE_H
#define SYSTEMS_VENUE_SHARED_VENUE_MONEY_SRC_VENUE_MONEY_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_money/venue_money.h"

void venue_money_money_on_night_figures(venue_money_money *state, const ev_head *head,
                                        const money_sales_night_figures *event, ev_bytes tail);
void venue_money_money_on_device_set(venue_money_money *state, const ev_head *head, const books_fiscal_device_set *event);

#endif
