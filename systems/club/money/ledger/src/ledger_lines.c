#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

typedef struct {
    ledger_view_t *out;
    size_t cap;
    size_t skip;
    size_t written;
    size_t matched;
} ledger_page_t;

static bool in_set(uint32_t set, uint8_t value) {
    return set == 0 || (value < 32u && (set & (1u << value)) != 0);
}

static bool line_passes(const ledger_slice_t *ledger, const ledger_filter_t *filter, uint16_t line) {
    const ledger_record_t *record;
    int32_t night = ledger_line_night(ledger, line);
    if (night < filter->from_night || night > filter->to_night) return false;
    if (ledger_line_is_count(line)) return filter->with_counts == 1;
    record = &ledger->entries[line];
    return in_set(filter->kinds, record->kind) && in_set(filter->categories, record->category) &&
           in_set(filter->directions, record->direction);
}

static ledger_view_t view_of(const ledger_slice_t *ledger, uint16_t line, int64_t balance) {
    ledger_view_t view;
    memset(&view, 0, sizeof view);
    if (ledger_line_is_count(line)) {
        view.count = (uint32_t)(line - LEDGER_ORDER_COUNT_BASE) + 1u;
    } else {
        view.entry = (uint32_t)line + 1u;
    }
    view.night = ledger_line_night(ledger, line);
    view.balance_cents = balance;
    return view;
}

static void page_add(ledger_page_t *page, ledger_view_t view) {
    page->matched++;
    if (page->matched <= page->skip || page->written >= page->cap) return;
    page->out[page->written++] = view;
}

static bool lines_args_ok(const ledger_slice_t *ledger, const ledger_filter_t *filter, const ledger_view_t *out,
                          size_t cap, const size_t *matched) {
    if (ledger == NULL || filter == NULL || out == NULL || matched == NULL || cap == 0) return false;
    return filter->from_night <= filter->to_night;
}

size_t ledger_lines(const ledger_slice_t *ledger, const ledger_filter_t *filter, size_t skip, ledger_view_t *out,
                    size_t cap, size_t *matched) {
    ledger_page_t page = {out, cap, skip, 0, 0};
    int64_t balance = 0;
    uint32_t slot;
    if (matched != NULL) *matched = 0;
    if (!lines_args_ok(ledger, filter, out, cap, matched)) return 0;
    for (slot = 0; slot < ledger_lines_used(ledger); slot++) {
        uint16_t line = ledger->order[slot];
        if (!ledger_line_is_count(line)) balance += ledger_signed_cents(&ledger->entries[line]);
        if (line_passes(ledger, filter, line)) page_add(&page, view_of(ledger, line, balance));
    }
    *matched = page.matched;
    return page.written;
}
