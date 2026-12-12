#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/invoices/watch/tests/watch_foreign.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/catalog/money_catalog.h"

static const ev_entry *const bound_entries[WATCH_BIND_COUNT] = {
    &bank_payreq_added_entry, &bank_payreq_payment_marked_entry, &bank_payreq_cancel_recorded_entry,
    &money_ledger_entry_added_entry, &money_ledger_entry_voided_entry};

bool watch_foreign_open(watch_foreign *foreign, const ev_catalog *base) {
    uint16_t count = base == NULL ? 0 : base->entry_count;
    memset(foreign, 0, sizeof *foreign);
    if (count > WATCH_FOREIGN_BASE_CAP) return false;
    if (count > 0) memcpy(foreign->entries, base->entries, count * sizeof foreign->entries[0]);
    memcpy(foreign->entries + count, bound_entries, sizeof bound_entries);
    foreign->catalog = (ev_catalog){.name = base == NULL ? "money.foreign" : base->name, .scope = EV_SCOPE_FOREIGN,
                                    .entries = foreign->entries, .entry_count = count};
    foreign->catalog.entry_count += WATCH_BIND_COUNT;
    if (base != NULL) {
        foreign->catalog.libraries = base->libraries;
        foreign->catalog.library_count = base->library_count;
    }
    foreign->first = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS;
    foreign->first += count;
    return true;
}

uint16_t watch_foreign_kind(const watch_foreign *foreign, uint16_t bind) {
    uint16_t kind = foreign->first;
    kind += bind;
    kind -= WATCH_BIND_PAYREQ_ADDED;
    return kind;
}
