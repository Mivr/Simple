#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

static bool cell_ok(const ledger_record_t *record) {
    return record->direction < LEDGER_DIRECTION_SLOTS && record->kind < LEDGER_KIND_SLOTS &&
           record->category < LEDGER_CATEGORY_SLOTS;
}

static void add_cell(ledger_totals_t *totals, const ledger_record_t *record) {
    if (!cell_ok(record)) return;
    totals->cents[record->direction][record->kind][record->category] += record->amount_cents;
    totals->entries[record->direction][record->kind][record->category]++;
}

static void add_live(ledger_totals_t *totals, const ledger_record_t *record) {
    if (record->direction == LEDGER_OUT) {
        totals->out_cents += record->amount_cents;
        totals->out_entries++;
    } else {
        totals->in_cents += record->amount_cents;
        totals->in_entries++;
    }
    if (record->kind == LEDGER_KIND_INCOME && record->till != LEDGER_TILL_NONE) {
        totals->till_cents += record->amount_cents;
        totals->till_entries++;
    }
    add_cell(totals, record);
}

static void add_entries(const ledger_slice_t *ledger, ledger_totals_t *totals) {
    uint32_t slot;
    for (slot = 0; slot < ledger->n_entries && slot < LEDGER_ENTRIES_CAP; slot++) {
        const ledger_record_t *record = &ledger->entries[slot];
        if (record->night < totals->from_night || record->night > totals->to_night) continue;
        if ((record->flags & LEDGER_FLAG_VOIDED) != 0) {
            totals->voided++;
        } else {
            add_live(totals, record);
        }
    }
}

static uint32_t counts_in(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night) {
    uint32_t slot, counts = 0;
    for (slot = 0; slot < ledger->n_counts && slot < LEDGER_COUNTS_CAP; slot++) {
        if (ledger->counts[slot].night >= from_night && ledger->counts[slot].night <= to_night) counts++;
    }
    return counts;
}

bool ledger_totals(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, ledger_totals_t *out) {
    if (ledger == NULL || out == NULL || from_night > to_night) return false;
    memset(out, 0, sizeof *out);
    out->from_night = from_night;
    out->to_night = to_night;
    out->opening_cents = from_night == INT32_MIN ? 0 : ledger_balance_after(ledger, from_night - 1);
    out->closing_cents = ledger_balance_after(ledger, to_night);
    add_entries(ledger, out);
    out->counts = counts_in(ledger, from_night, to_night);
    return true;
}
