#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_SRC_MONEY_LEDGER_SHARED_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_SRC_MONEY_LEDGER_SHARED_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

void money_ledger_shared_ledger_on_entry_added(money_ledger_shared_ledger *ledger, const ev_head *head,
                                               const money_ledger_entry_added *event, ev_bytes tail);
void money_ledger_shared_ledger_on_entry_voided(money_ledger_shared_ledger *ledger, const ev_head *head,
                                                const money_ledger_entry_voided *event, ev_bytes tail);
void money_ledger_shared_ledger_on_count_recorded(money_ledger_shared_ledger *ledger, const ev_head *head,
                                                  const money_ledger_count_recorded *event, ev_bytes tail);
void money_ledger_shared_ledger_on_rejected(money_ledger_shared_ledger *ledger, const ev_head *head,
                                            const money_ledger_rejected *event);

#endif
