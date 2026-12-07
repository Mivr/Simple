#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_part.h"

typedef struct fill {
    money_ledger_shared_view *rows;
    size_t cap;
    size_t skip;
    size_t written;
    size_t matched;
} fill;

static bool in_set(uint32_t set, uint8_t value) {
    return set == 0 || (value < 32u && (set & (1u << value)) != 0);
}

static bool entry_passes(const money_ledger_shared_record *record, const money_ledger_shared_filter *filter) {
    if (!in_set(filter->kinds, record->kind) || !in_set(filter->categories, record->category)) return false;
    return in_set(filter->directions, record->direction);
}

static bool line_passes(const ledger_part *ledger, const money_ledger_shared_filter *filter, uint16_t line) {
    int32_t night = money_ledger_shared_line_night(ledger, line);
    if (night < filter->from_night || night > filter->to_night) return false;
    if (money_ledger_shared_line_is_count(line)) return filter->with_counts == 1;
    return entry_passes(&ledger->entries[line], filter);
}

static money_ledger_shared_view row_of(const ledger_part *ledger, uint16_t line, int64_t balance) {
    money_ledger_shared_view row;
    memset(&row, 0, sizeof row);
    if (money_ledger_shared_line_is_count(line)) row.count = (uint32_t)(line - LEDGER_SHARED_ORDER_COUNT_BASE) + 1u;
    else row.entry = (uint32_t)line + 1u;
    row.night = money_ledger_shared_line_night(ledger, line);
    row.balance_cents = balance;
    return row;
}

static void fill_add(fill *held, money_ledger_shared_view row) {
    held->matched++;
    if (held->matched <= held->skip || held->written >= held->cap) return;
    held->rows[held->written++] = row;
}

static bool arguments_ok(const ledger_part *ledger, const money_ledger_shared_filter *filter, const money_ledger_shared_page *page,
                         const money_ledger_shared_view *rows) {
    if (ledger == NULL || filter == NULL || page == NULL || rows == NULL) return false;
    return page->cap != 0 && filter->from_night <= filter->to_night;
}

size_t money_ledger_shared_lines(const ledger_part *ledger, const money_ledger_shared_filter *filter, money_ledger_shared_page *page,
                                 money_ledger_shared_view *rows) {
    fill held = {rows, 0, 0, 0, 0};
    int64_t balance = 0;
    uint32_t used;
    if (page != NULL) page->matched = 0;
    if (!arguments_ok(ledger, filter, page, rows)) return 0;
    held.cap = page->cap;
    held.skip = page->skip;
    used = money_ledger_shared_lines_used(ledger);
    for (uint32_t slot = 0; slot < used; slot++) {
        uint16_t line = ledger->order[slot];
        if (!money_ledger_shared_line_is_count(line)) balance += money_ledger_shared_signed_cents(&ledger->entries[line]);
        if (line_passes(ledger, filter, line)) fill_add(&held, row_of(ledger, line, balance));
    }
    page->matched = held.matched;
    return held.written;
}
