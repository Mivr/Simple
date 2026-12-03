#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_FUZZ_EVENT_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_FUZZ_EVENT_H

#include <stdint.h>

#include "systems/money/shared/money_bank/tests/money_bank_model.h"

enum { FUZZ_OP_BYTES = 16, FUZZ_OP_KINDS = 7 };

void fuzz_event_build(const uint8_t *record, uint32_t known_requests, model_fact *fact);
bool fuzz_event_layout_ok(const model_fact *fact);

#endif
