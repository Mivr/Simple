#ifndef CARDPAY_TESTS_CPFX_H
#define CARDPAY_TESTS_CPFX_H

#include "systems/club/bank/cardpay/cardpay.h"

enum { CPFX_NIGHT = 20792, CPFX_EVENING_S = 36000, CPFX_FACTS_CAP = 1 };

const ev_type_t *cpfx_row(uint16_t type_id);
ev_t cpfx_ev(uint16_t type, const void *payload, size_t bytes);
int64_t cpfx_start(int32_t night);
int64_t cpfx_evening(int32_t night);

void cpfx_id(uint8_t sale_id[CLUB_ID_BYTES], uint32_t number);
cardpay_sale_t cpfx_sale(uint32_t number, int32_t night, int32_t amount_cents);
cardpay_sale_t cpfx_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents);

unsigned cpfx_react(const cardpay_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
unsigned cpfx_deliver(cardpay_slice_t *slice, const ev_t *command, ev_t *out);
unsigned cpfx_put_sale(cardpay_slice_t *slice, const cardpay_sale_t *sale, ev_t *out);
unsigned cpfx_put_mark(cardpay_slice_t *slice, int64_t up_to_utc, ev_t *out);
void cpfx_fold(cardpay_slice_t *slice, uint16_t type, const void *payload, size_t bytes);
void cpfx_fold_sale(cardpay_slice_t *slice, const cardpay_sale_t *sale);
void cpfx_fold_mark(cardpay_slice_t *slice, int64_t up_to_utc);

cardpay_rejected_t cpfx_rejected(const ev_t *event);
bool cpfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);
cardpay_sale_t cpfx_sale_of(const ev_t *event);

sales_receipt_t cpfx_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents);
void cpfx_fold_receipt(sales_slice_t *sales, const sales_receipt_t *receipt);
void cpfx_fold_sales_mark(sales_slice_t *sales, int64_t up_to_utc);
#endif
