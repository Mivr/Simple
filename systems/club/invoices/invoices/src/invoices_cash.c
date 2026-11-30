#include "systems/club/invoices/invoices/src/invoices_internal.h"

typedef struct {
    const invoices_slice_t *slice;
    const ledger_slice_t *ledger;
    int64_t euro_cents;
    int32_t issued_day;
    int32_t first_night;
    int32_t last_night;
} cash_search_t;

static bool entry_linked(const invoices_slice_t *slice, uint32_t entry) {
    uint32_t invoice;
    for (invoice = 1; invoice <= invoices_used(slice); invoice++) {
        const invoices_record_t *record = &slice->records[invoice - 1u];
        if (record->paid_by == INVOICES_PAID_BY_LEDGER && record->paid_ref == entry) return true;
    }
    return false;
}

static bool cash_matches(const cash_search_t *search, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(search->ledger, entry);
    if (record == NULL || (record->flags & LEDGER_FLAG_VOIDED) != 0) return false;
    if (record->direction != LEDGER_OUT || record->kind != LEDGER_KIND_EXPENSE) return false;
    if ((int64_t)record->amount_cents != search->euro_cents) return false;
    if (record->night < search->first_night || record->night > search->last_night) return false;
    return !entry_linked(search->slice, entry);
}

static int32_t distance(const cash_search_t *search, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(search->ledger, entry);
    int32_t gap = record == NULL ? 0 : record->night - search->issued_day;
    return gap < 0 ? -gap : gap;
}

static size_t place(const cash_search_t *search, const uint32_t *entries, size_t written, uint32_t entry) {
    int32_t gap = distance(search, entry);
    size_t position = 0;
    while (position < written && distance(search, entries[position]) <= gap) position++;
    return position;
}

static size_t insert(const cash_search_t *search, uint32_t *entries, size_t written, size_t cap, uint32_t entry) {
    size_t position = place(search, entries, written, entry);
    size_t last = written < cap ? written : cap - 1u;
    if (position >= cap) return written;
    while (last > position) {
        entries[last] = entries[last - 1u];
        last--;
    }
    entries[position] = entry;
    return written < cap ? written + 1u : cap;
}

static bool search_for(const invoices_slice_t *slice, const ledger_slice_t *ledger, uint32_t invoice,
                       cash_search_t *search) {
    const invoices_record_t *record = invoices_record(slice, invoice);
    int64_t euro = invoices_gross_cents(slice, invoice);
    if (record == NULL || ledger == NULL || euro <= 0 || record->issued_day == 0) return false;
    search->slice = slice;
    search->ledger = ledger;
    search->euro_cents = euro;
    search->issued_day = record->issued_day;
    search->first_night = record->issued_day - INVOICES_CASH_DAYS_BEFORE;
    search->last_night = (record->due_day != 0 ? record->due_day : record->issued_day) + INVOICES_CASH_DAYS_AFTER;
    return true;
}

size_t invoices_cash_candidates(const invoices_slice_t *slice, const ledger_slice_t *ledger, uint32_t invoice,
                                uint32_t *entries, size_t cap) {
    cash_search_t search;
    size_t written = 0;
    uint32_t entry;
    if (entries == NULL || cap == 0 || !search_for(slice, ledger, invoice, &search)) return 0;
    for (entry = 1; ledger_entry(ledger, entry) != NULL; entry++) {
        if (cash_matches(&search, entry)) written = insert(&search, entries, written, cap, entry);
    }
    return written;
}
