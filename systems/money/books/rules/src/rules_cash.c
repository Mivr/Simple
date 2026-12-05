#include "systems/money/books/rules/src/rules_part.h"

static bool rules_linked_sum(const rules_inputs *reads, uint32_t entry) {
    uint32_t linked[RULES_LINKED_MAX];
    size_t count = rules_linked(reads, entry, linked, RULES_LINKED_MAX);
    int64_t sum = 0, open = 0;
    if (count == 0 || count > RULES_LINKED_MAX) return false;
    for (size_t position = 0; position < count; position++) {
        if (!rules_invoice_open(reads, linked[position], &open)) return false;
        if (!rules_add_checked(sum, open, &sum)) return false;
    }
    return sum == -rules_open(reads, BOOKS_MEMBER_CASH, entry);
}

static bool rules_cash_only(const rules_inputs *reads, const money_ledger_shared_record *entry, rules_item *item) {
    rules_candidate found = rules_candidate_of(RULES_CASH_ONLY, BOOKS_MEMBER_REASON);
    uint32_t linked = 0, seen = 0;
    found.reason = BOOKS_REASON_COUNT_DIFFERENCE;
    found.certain = entry->kind == LEDGER_SHARED_KIND_CORRECTION ? 1u : 0u;
    if (entry->kind != LEDGER_SHARED_KIND_CORRECTION) {
        if (entry->category != LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) return false;
        if (rules_linked(reads, item->item, &linked, 1) != 0) return false;
        found.reason = BOOKS_REASON_UNDOCUMENTED;
        found.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
        found.night = entry->night;
    }
    rules_keep(item, &found, &seen);
    return true;
}

bool rules_cash_rules(const rules_inputs *reads, rules_item *item) {
    const money_ledger_shared_record *entry = rules_entry(reads, item->item);
    rules_candidate found = rules_candidate_of(RULES_LINKED_INVOICES, BOOKS_MEMBER_INVOICE);
    uint32_t seen = 0;
    if (entry == NULL) return false;
    if (!rules_linked_sum(reads, item->item)) return rules_cash_only(reads, entry, item);
    found.certain = 1;
    rules_keep(item, &found, &seen);
    return true;
}
