#ifndef SYSTEMS_MONEY_BANK_CARDPAY_SRC_CARDPAY_GLUE_H
#define SYSTEMS_MONEY_BANK_CARDPAY_SRC_CARDPAY_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/cardpay/cardpay.h"

enum { CARDPAY_NO_PROBLEM = 0 };

const money_bank_bank *cardpay_read_bank(const ev_view *view);

bool cardpay_emit_sale_set(ev_out *out, const bank_cardpay_sale *event);
bool cardpay_emit_taken_up_to(ev_out *out, const bank_cardpay_mark *event);
bool cardpay_emit_rejected(ev_out *out, const bank_cardpay_rejected *event);

void cardpay_on_put_sale(const ev_view *view, const ev_head *head, const bank_cardpay_sale *event, ev_out *out);
void cardpay_on_put_taken_up_to(const ev_view *view, const ev_head *head, const bank_cardpay_mark *event, ev_out *out);

bool cardpay_night_in_range(int32_t night);
uint8_t cardpay_sale_problem(const bank_cardpay_sale *sale);
bool cardpay_mark_valid(int64_t up_to_utc);
int64_t cardpay_difference(int64_t left, int64_t right);

void cardpay_pair_whole_night(const money_bank_bank *bank, const money_sales_shared_sales *sales, cardpay_match *match);

#endif
