#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

static bool cell_ok(const money_ledger_shared_record *record) {
    if (record->direction >= LEDGER_SHARED_DIRECTION_SLOTS || record->kind >= LEDGER_SHARED_KIND_SLOTS) return false;
    return record->category < LEDGER_SHARED_CATEGORY_SLOTS;
}

static void add_cell(money_ledger_shared_totals *totals, const money_ledger_shared_record *record) {
    if (!cell_ok(record)) return;
    totals->cents[record->direction][record->kind][record->category] += record->amount_cents;
    totals->entries[record->direction][record->kind][record->category]++;
}

static void add_live(money_ledger_shared_totals *totals, const money_ledger_shared_record *record) {
    if (record->direction == LEDGER_SHARED_OUT) {
        totals->out_cents += record->amount_cents;
        totals->out_entries++;
    } else {
        totals->in_cents += record->amount_cents;
        totals->in_entries++;
    }
    if (record->kind == LEDGER_SHARED_KIND_INCOME && record->till != LEDGER_SHARED_TILL_NONE) {
        totals->till_cents += record->amount_cents;
        totals->till_entries++;
    }
    add_cell(totals, record);
}

static void add_entries(const ledger_part *ledger, money_ledger_shared_totals *totals) {
    uint32_t used = money_ledger_shared_clamp(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    for (uint32_t slot = 0; slot < used; slot++) {
        const money_ledger_shared_record *record = &ledger->entries[slot];
        if (record->night < totals->from_night || record->night > totals->to_night) continue;
        if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) totals->voided++;
        else add_live(totals, record);
    }
}

static uint32_t counts_in(const ledger_part *ledger, int32_t from_night, int32_t to_night) {
    uint32_t used = money_ledger_shared_clamp(ledger->n_counts, LEDGER_SHARED_COUNTS_CAP);
    uint32_t counts = 0;
    for (uint32_t slot = 0; slot < used; slot++) {
        if (ledger->counts[slot].night >= from_night && ledger->counts[slot].night <= to_night) counts++;
    }
    return counts;
}

bool money_ledger_shared_totals_of(const ledger_part *ledger, int32_t from_night, int32_t to_night, money_ledger_shared_totals *totals) {
    if (ledger == NULL || totals == NULL || from_night > to_night) return false;
    memset(totals, 0, sizeof *totals);
    totals->from_night = from_night;
    totals->to_night = to_night;
    totals->opening_cents = from_night == INT32_MIN ? 0 : money_ledger_shared_balance_after(ledger, from_night - 1);
    totals->closing_cents = money_ledger_shared_balance_after(ledger, to_night);
    add_entries(ledger, totals);
    totals->counts = counts_in(ledger, from_night, to_night);
    return true;
}
