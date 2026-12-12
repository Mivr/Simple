#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthcheck/tests/monthcheck_foreign.h"

static const ev_entry *const bound_entries[MONTHCHECK_BIND_COUNT] = {
    &money_ledger_entry_added_entry,     &money_ledger_entry_voided_entry,        &money_ledger_count_recorded_entry,
    &money_sales_receipt_set_entry,      &money_sales_night_totals_set_entry,     &money_sales_night_totals_dropped_entry,
    &money_sales_taken_up_to_entry};

static void take_libraries(monthcheck_foreign *foreign, const ev_catalog *base) {
    if (base == NULL) return;
    foreign->catalog.libraries = base->libraries;
    foreign->catalog.library_count = base->library_count;
}

bool monthcheck_foreign_open(monthcheck_foreign *foreign, const ev_catalog *base) {
    uint16_t count = base == NULL ? 0 : base->entry_count;
    memset(foreign, 0, sizeof *foreign);
    if (count > MONTHCHECK_FOREIGN_BASE_CAP) return false;
    if (count > 0) memcpy(foreign->entries, base->entries, count * sizeof foreign->entries[0]);
    memcpy(foreign->entries + count, bound_entries, sizeof bound_entries);
    foreign->catalog = (ev_catalog){.name = base == NULL ? "money.foreign" : base->name, .scope = EV_SCOPE_FOREIGN,
                                    .entries = foreign->entries, .entry_count = count};
    foreign->catalog.entry_count += MONTHCHECK_BIND_COUNT;
    take_libraries(foreign, base);
    foreign->first = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS;
    foreign->first += count;
    return true;
}

uint16_t monthcheck_foreign_kind(const monthcheck_foreign *foreign, uint16_t bind) {
    uint16_t kind = foreign->first;
    kind += bind;
    kind -= MONTHCHECK_BIND_LEDGER_ADDED;
    return kind;
}
