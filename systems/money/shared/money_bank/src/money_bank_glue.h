#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_SRC_MONEY_BANK_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_SRC_MONEY_BANK_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_bank/money_bank.h"

void money_bank_bank_on_sale_set(money_bank_bank *state, const ev_head *head, const bank_cardpay_sale *event);
void money_bank_bank_on_taken_up_to(money_bank_bank *state, const ev_head *head, const bank_cardpay_mark *event);
void money_bank_bank_on_cardpay_rejected(money_bank_bank *state, const ev_head *head, const bank_cardpay_rejected *event);
void money_bank_bank_on_added(money_bank_bank *state, const ev_head *head, const bank_payreq_added *event, ev_bytes tail);
void money_bank_bank_on_payment_marked(money_bank_bank *state, const ev_head *head,
                                       const bank_payreq_payment_marked *event);
void money_bank_bank_on_cancel_recorded(money_bank_bank *state, const ev_head *head,
                                        const bank_payreq_cancel_recorded *event);
void money_bank_bank_on_payreq_rejected(money_bank_bank *state, const ev_head *head, const bank_payreq_rejected *event);

#endif
