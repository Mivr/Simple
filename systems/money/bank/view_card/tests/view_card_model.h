#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_MODEL_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { MODEL_TEXT_BYTES = 60000, MODEL_BUDGET = 24000, MODEL_RESERVE = 128, MODEL_NIGHTS_MAX = 62, MODEL_TXNS_SHOWN = 50 };

typedef struct model_state {
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
    const wallet_book *wallet;
    int32_t tonight;
    uint32_t reserved;
} model_state;

bool view_card_model_valid_read(const bank_answered_card *answered);
core_str_t model_read(const model_state *state, const bank_answered_card *answered);

void view_card_model_reset(void);
void view_card_model_put(const char *literal);
void model_u64(uint64_t value);
void model_two(uint64_t value);
void view_card_model_put_bytes(const void *bytes, size_t length);
size_t model_length(void);
void model_truncate(size_t length);
const char *view_card_model_chars(void);
void view_card_model_cents(int64_t cents);
void view_card_model_eur(int64_t cents);
void model_date(int64_t day);
void model_time(int64_t utc);
void model_weekday(int32_t night, bool full);
void model_uuid(const uint8_t bytes[BANK_ID_BYTES]);
int64_t view_card_model_add(int64_t first, int64_t second);
int64_t view_card_model_subtract(int64_t first, int64_t second);
int64_t view_card_model_negate(int64_t value);
size_t model_limit(size_t start);
void model_count(uint64_t count, const char *one, const char *many);

void model_card_income(const model_state *state, const bank_answered_card *answered);
void model_wallet(const model_state *state, const bank_answered_card *answered);
void model_night(const model_state *state, int32_t night, uint32_t offset);
void model_unmatched(const cardpay_match *match, uint32_t offset, size_t start);
void model_difference(int64_t difference, bool sentence);

#endif
