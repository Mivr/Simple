#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_invoices/money_invoices.h"

typedef struct {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    const unsigned char *bytes;
} model_fact;

void model_start(const money_invoices_slice *preset);
void model_apply(const model_fact *fact);
const money_invoices_slice *model_image(void);

#endif
