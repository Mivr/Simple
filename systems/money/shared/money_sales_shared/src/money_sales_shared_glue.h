#ifndef SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_SRC_MONEY_SALES_SHARED_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_SRC_MONEY_SALES_SHARED_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

void money_sales_shared_sales_on_receipt_set(money_sales_shared_sales *state, const ev_head *head,
                                             const money_sales_receipt *event);
void money_sales_shared_sales_on_night_totals_set(money_sales_shared_sales *state, const ev_head *head,
                                                  const money_sales_night_totals *event);
void money_sales_shared_sales_on_night_totals_dropped(money_sales_shared_sales *state, const ev_head *head,
                                                      const money_sales_night_totals *event);
void money_sales_shared_sales_on_taken_up_to(money_sales_shared_sales *state, const ev_head *head,
                                             const money_sales_mark *event);
void money_sales_shared_sales_on_rejected(money_sales_shared_sales *state, const ev_head *head,
                                          const money_sales_rejected *event);

#endif
