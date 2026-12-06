#include "systems/money/money/view_cash_write/tests/view_cash_write_model.h"

#include <string.h>

enum { COUNTS_SHOWN = 16 };

typedef struct moved_count {
    uint32_t count;
    int64_t now;
    bool follows;
} moved_count;

static uint32_t lines_used(const money_ledger_shared_ledger *ledger) {
    uint32_t entries = ledger->n_entries < LEDGER_SHARED_ENTRIES_CAP ? ledger->n_entries : LEDGER_SHARED_ENTRIES_CAP;
    uint32_t counts = ledger->n_counts < LEDGER_SHARED_COUNTS_CAP ? ledger->n_counts : LEDGER_SHARED_COUNTS_CAP;
    return entries + counts;
}

static int64_t signed_cents(const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) return 0;
    return record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
}

static void moved_verdict(cwm_expect *expect, int64_t difference) {
    uint64_t size = difference < 0 ? (uint64_t)0 - (uint64_t)difference : (uint64_t)difference;
    if (size == 0u) cwm_append(expect, "exact");
    else if (size <= 1000u) cwm_append(expect, "within 10.00: till change");
    else if (size <= 5000u) cwm_append(expect, "10.00 to 50.00: recheck the payouts and storno receipts");
    else cwm_append(expect, "over 50.00: a real gap, walk the cash path");
}

static void moved_signed(cwm_expect *expect, int64_t cents) {
    if (cents >= 0) cwm_append(expect, "+");
    cwm_cents(expect, cents);
}

static void moved_still_stands(const cwm_input *input, cwm_expect *expect, const money_ledger_shared_count *count) {
    const money_ledger_shared_ledger *ledger = input->ledger;
    uint32_t number = count->correction_entry;
    const money_ledger_shared_record *correction = NULL;
    if (number < 1u || number > ledger->n_entries || number > LEDGER_SHARED_ENTRIES_CAP) return;
    correction = &ledger->entries[number - 1u];
    if ((correction->flags & LEDGER_SHARED_FLAG_VOIDED) != 0u) return;
    cwm_append(expect, " Its correction entry ");
    cwm_unsigned(expect, number);
    cwm_append(expect, " (");
    cwm_append(expect, correction->direction == LEDGER_SHARED_OUT ? "out " : "in ");
    cwm_cents(expect, correction->amount_cents);
    cwm_append(expect, ") still stands; void it if the difference is now explained.");
}

static void moved_line(const cwm_input *input, cwm_expect *expect, const moved_count *held, int64_t before) {
    const money_ledger_shared_count *count = &input->ledger->counts[held->count - 1u];
    cwm_append(expect, "Count ");
    cwm_unsigned(expect, held->count);
    cwm_append(expect, " of ");
    cwm_date(expect, count->night);
    cwm_append(expect, ": difference now ");
    moved_signed(expect, held->now);
    cwm_append(expect, " (");
    moved_verdict(expect, held->now);
    cwm_append(expect, "); it was ");
    moved_signed(expect, before);
    cwm_append(expect, ".");
    moved_still_stands(input, expect, count);
    cwm_append(expect, "\n");
}

static uint32_t collect(const cwm_input *input, uint32_t entry, moved_count *held, bool *more) {
    const money_ledger_shared_ledger *ledger = input->ledger;
    int64_t night = ledger->entries[entry - 1u].night;
    int64_t balance = 0;
    uint32_t taken = 0;
    bool seen = false;
    *more = false;
    for (uint32_t slot = 0; slot < lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        uint32_t index = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE);
        if (line < LEDGER_SHARED_ORDER_COUNT_BASE) {
            balance += signed_cents(&ledger->entries[line]);
            if ((uint32_t)line + 1u == entry) seen = true;
        } else if (index < LEDGER_SHARED_COUNTS_CAP && ledger->counts[index].night >= night) {
            if (taken == COUNTS_SHOWN) { *more = true; break; }
            held[taken++] = (moved_count){.count = index + 1u, .now = (int64_t)ledger->counts[index].counted_cents - balance, .follows = seen};
        }
    }
    return taken;
}

void cwm_moved(const cwm_input *input, cwm_expect *expect) {
    static moved_count held[COUNTS_SHOWN];
    static cwm_expect block;
    uint32_t entry = input->answered->subject;
    bool voiding = input->answered->call.ticket.tool == MONEY_TOOL_VOID_CASH_ENTRY;
    const money_ledger_shared_record *record = &input->ledger->entries[entry - 1u];
    int64_t effect = record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
    bool more = false;
    uint32_t taken = 0;
    block.length = 0;
    expect->moved[0] = 0;
    if ((input->answered->flags & 2u) == 0u || input->answered->call.ticket.tool == MONEY_TOOL_RECORD_CASH_COUNT) return;
    taken = collect(input, entry, held, &more);
    for (uint32_t index = 0; index < taken; index++) {
        int64_t before = voiding ? held[index].now - effect : held[index].now + effect;
        if (held[index].follows && before != held[index].now) moved_line(input, &block, &held[index], before);
    }
    if (more) cwm_append(&block, "Other counts after it may have changed too; see list_cash_counts.\n");
    memcpy(expect->moved, block.text, block.length);
    expect->moved[block.length] = 0;
}
