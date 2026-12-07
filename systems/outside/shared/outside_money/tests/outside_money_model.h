#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_MODEL_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum { MODEL_NONE = 0x7FFFFFFF };

uint32_t model_count_up(uint32_t count);
uint32_t model_count_down(uint32_t count);
uint32_t model_find_group(const outside_money_pos *pos, uint32_t group);
void model_pos_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload);
void model_category_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload);
void model_item_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload);
void model_money_apply(outside_money_money *model, uint16_t kind, const unsigned char *payload);
void outside_money_model_apply(outside_money_money *model, uint16_t kind, const unsigned char *payload);

uint32_t model_next_waiting(const outside_money_pos *pos, uint32_t after);
uint32_t model_category_next_waiting(const outside_money_pos *pos, uint32_t after);
size_t model_open_receipts(const outside_money_sales *sales, uint32_t *out, size_t cap);
uint32_t model_item_pos_id(const outside_money_pos *pos, uint32_t key);
uint64_t model_primary(const outside_money_wallet *wallet, uint16_t currency);

#endif
