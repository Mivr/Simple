#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_MODEL_CHECK_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_MODEL_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_model.h"

bool model_state_matches(const model *held, const money_ledger_shared_ledger *state);
bool model_texts_match(const model *held, const money_ledger_shared_ledger *state);
bool model_selectors_match(const model *held, const money_ledger_shared_ledger *state, int32_t night);
bool model_counts_match(const model *held, const money_ledger_shared_ledger *state);
bool model_totals_match(const model *held, const money_ledger_shared_ledger *state, int32_t from_night, int32_t to_night);
bool model_lookups_match(const model *held, const money_ledger_shared_ledger *state);
bool model_text_selectors_match(const model *held, const money_ledger_shared_ledger *state);
int64_t ledger_shared_model_balance_before(const model *held, uint32_t slot);
int64_t ledger_shared_model_balance_after(const model *held, int32_t night);

#endif
