#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_SRC_OUTSIDE_MONEY_PART_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_SRC_OUTSIDE_MONEY_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/shared/outside_money/outside_money.h"

enum { OUTSIDE_MONEY_MISSING = 0x40000000 };

uint32_t outside_money_up(uint32_t count);
uint32_t outside_money_down(uint32_t count);
bool outside_money_all_zero(const void *bytes, size_t count);
core_str_t outside_money_text(const char *text, size_t bytes);
core_str_t outside_money_empty_text(void);
void outside_money_club_inv(uint32_t key, char *inv);

uint32_t outside_money_item_at(const outside_money_pos *pos, uint32_t key);
uint32_t outside_money_change_at(const outside_money_pos *pos, uint32_t change);
uint32_t outside_money_change_at_key(const outside_money_pos *pos, uint32_t key);
uint32_t outside_money_group_at(const outside_money_pos *pos, uint32_t group);
uint32_t outside_money_category_at_change(const outside_money_pos *pos, uint32_t change);
void outside_money_free_change_of(outside_money_pos *pos, uint32_t key);
void outside_money_category_freed(outside_money_pos *pos, uint32_t slot);

uint32_t outside_money_night_lower(const int32_t *nights, uint32_t used, int32_t night);
bool outside_money_night_held(const int32_t *nights, uint32_t used, int32_t night);
void outside_money_night_insert(int32_t *nights, uint32_t *count, uint32_t cap, int32_t night);
uint32_t outside_money_used(uint32_t count, uint32_t cap);

bool outside_money_receipt_valid(const money_sales_receipt *receipt);
bool outside_money_sale_valid(const bank_cardpay_sale *sale);
bool outside_money_card_mark_valid(const bank_cardpay_mark *mark);
bool outside_money_balance_valid(const bank_wallet_balance *balance);
bool outside_money_txn_valid(const bank_wallet_txn *txn);

#endif
