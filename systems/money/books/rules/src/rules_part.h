#ifndef SYSTEMS_MONEY_BOOKS_RULES_SRC_RULES_PART_H
#define SYSTEMS_MONEY_BOOKS_RULES_SRC_RULES_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/rules/rules.h"

enum {
    RULES_KIND_CARD_SETTLEMENT = 1,
    RULES_KIND_FEE = 2,
    RULES_KIND_OWN_TRANSFER = 5,
    RULES_KIND_PAYOUT = 6,
    RULES_KIND_CASH_DEPOSIT = 7
};

typedef struct rules_oldest {
    size_t count;
    uint32_t ids[RULES_IBAN_INVOICES_MAX];
    int32_t days[RULES_IBAN_INVOICES_MAX];
} rules_oldest;

bool rules_reads_whole(const rules_inputs *reads);
const books_bankbook_line_set *rules_line(const rules_inputs *reads, uint32_t line);
const money_ledger_shared_record *rules_entry(const rules_inputs *reads, uint32_t entry);
uint32_t rules_lines_used(const rules_inputs *reads);
uint32_t rules_entries_used(const rules_inputs *reads);
bool rules_add_checked(int64_t left, int64_t right, int64_t *sum);
bool rules_subtract_checked(int64_t left, int64_t right, int64_t *difference);
int64_t rules_day_gap(int32_t first, int32_t second);
int32_t rules_day_before(int32_t day);

rules_candidate rules_candidate_of(uint8_t rule, uint8_t kind);
void rules_keep(rules_item *item, const rules_candidate *found, uint32_t *seen);
void rules_settle_certainty(rules_item *item, uint32_t seen);

bool rules_invoice_open(const rules_inputs *reads, uint32_t invoice, int64_t *open);
size_t rules_linked(const rules_inputs *reads, uint32_t entry, uint32_t *out, size_t cap);
void rules_keep_oldest(const rules_inputs *reads, rules_oldest *oldest, uint32_t invoice);
bool rules_combination(const rules_inputs *reads, const rules_oldest *oldest, int64_t target, rules_candidate *found);
bool rules_names_a_fee(core_str_t reference);
bool rules_number_in(core_str_t number, core_str_t reference);

bool rules_bank_rules(const rules_inputs *reads, rules_item *item);
bool rules_invoice_rules(const rules_inputs *reads, rules_item *item);
bool rules_cash_rules(const rules_inputs *reads, rules_item *item);

#endif
