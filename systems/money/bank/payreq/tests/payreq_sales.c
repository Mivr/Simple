#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/payreq/tests/payreq_sales.h"
#include "systems/money/money/catalog/money_catalog.h"

static const ev_entry *const sales_entries[PAYREQ_SALES_ENTRIES] = {
    &money_sales_receipt_set_entry, &money_sales_night_totals_set_entry, &money_sales_night_totals_dropped_entry,
    &money_sales_taken_up_to_entry, &money_sales_rejected_entry};

bool payreq_sales_foreign_open(payreq_sales_foreign *foreign, const ev_catalog *base) {
    uint16_t count = base == NULL ? 0 : base->entry_count;
    memset(foreign, 0, sizeof *foreign);
    if (count > PAYREQ_SALES_BASE_CAP) return false;
    if (count > 0) memcpy(foreign->entries, base->entries, count * sizeof foreign->entries[0]);
    memcpy(foreign->entries + count, sales_entries, sizeof sales_entries);
    foreign->catalog = (ev_catalog){.name = base == NULL ? "money.foreign" : base->name, .scope = EV_SCOPE_FOREIGN,
                                    .entries = foreign->entries, .entry_count = count};
    foreign->catalog.entry_count += PAYREQ_SALES_ENTRIES;
    if (base != NULL) {
        foreign->catalog.libraries = base->libraries;
        foreign->catalog.library_count = base->library_count;
    }
    foreign->first = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS;
    foreign->first += count;
    return true;
}

uint16_t payreq_sales_kind(const payreq_sales_foreign *foreign, uint16_t bind) {
    uint16_t kind = foreign->first;
    kind += bind;
    kind -= PAYREQ_BIND_RECEIPT_SET;
    return kind;
}
