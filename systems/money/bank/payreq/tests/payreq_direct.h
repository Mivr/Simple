#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_DIRECT_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

evplan_rc direct_open(evwire_report *report);
void payreq_direct_reset(void);
const evplan *direct_plan(void);
const evplan_instance *payreq_direct_instance(void);
payreq_state *direct_payreq(void);
money_bank_bank *payreq_direct_bank(void);
money_invoices_slice *payreq_direct_invoices(void);
money_ledger_shared_ledger *direct_ledger(void);
money_sales_shared_sales *payreq_direct_sales(void);

bool payreq_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool direct_ask(const bank_payreq_request *request, const char *reason);
uint32_t payreq_direct_count(uint16_t kind);
bool payreq_direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
bool payreq_direct_sound(void);
uint32_t payreq_direct_total(void);
void payreq_direct_drop_reads(bool dropped);
bool direct_answered(bank_answered_requests *answered);
bool direct_refused_with(uint8_t reason);

#endif
