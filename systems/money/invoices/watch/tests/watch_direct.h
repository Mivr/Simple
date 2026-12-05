#ifndef SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_DIRECT_H
#define SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { DIRECT_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

evplan_rc direct_open(evwire_report *report);
void direct_reset(void);
const evplan_instance *direct_instance(void);
watch_state *direct_watch(void);
money_invoices_slice *direct_invoices(void);
money_bank_bank *direct_bank(void);
money_ledger_shared_ledger *direct_ledger(void);

bool direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool direct_tick(int64_t time_us);
uint32_t direct_count(uint16_t kind);
bool direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
bool direct_sound(void);
uint32_t direct_total(void);
void direct_drop_reads(bool dropped);

#endif
