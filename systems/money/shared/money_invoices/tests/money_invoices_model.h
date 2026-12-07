#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_invoices/money_invoices.h"

typedef struct model_fact {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    const unsigned char *bytes;
} model_fact;

void money_invoices_model_start(const money_invoices_slice *preset);
void money_invoices_model_apply(const model_fact *fact);
const money_invoices_slice *model_image(void);
uint8_t model_state(uint32_t invoice);
int32_t model_due_day(uint32_t invoice);
int64_t money_invoices_model_gross(uint32_t invoice);
bool model_totals_differ(uint32_t invoice);
uint8_t money_invoices_model_pay_state(uint32_t invoice, const money_invoices_link *link);
bool model_should_notify(uint32_t invoice, int32_t today, const money_invoices_link *link);

#endif
