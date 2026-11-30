#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

uint16_t ledgertool_note_len(const ledgertool_ctx_t *ctx, uint32_t entry) {
    if (entry == 0 || entry > LEDGER_ENTRIES_CAP || ledger_entry(ctx->ledger, entry) == NULL) return 0;
    return ctx->texts->entries[entry - 1u].note_len;
}

static ledger_filter_t lines_from(int32_t from_night, int32_t to_night) {
    ledger_filter_t filter;
    memset(&filter, 0, sizeof filter);
    filter.from_night = from_night;
    filter.to_night = to_night;
    filter.with_counts = 1;
    return filter;
}

static size_t page(ledgertool_ctx_t *ctx, const ledger_filter_t *filter, size_t skip, size_t *matched) {
    return ledger_lines(ctx->ledger, filter, skip, ctx->views, LEDGERTOOL_PAGE_LINES, matched);
}

bool ledgertool_entry_view(ledgertool_ctx_t *ctx, uint32_t entry, ledger_view_t *view) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    ledger_filter_t filter;
    size_t skip = 0, matched = 0, got, at;
    if (record == NULL) return false;
    filter = lines_from(record->night, record->night);
    do {
        got = page(ctx, &filter, skip, &matched);
        for (at = 0; at < got; at++) {
            if (ctx->views[at].entry != entry) continue;
            *view = ctx->views[at];
            return true;
        }
        skip += got;
    } while (got > 0 && skip < matched);
    return false;
}

static uint32_t count_in_page(const ledgertool_ctx_t *ctx, size_t got, uint32_t entry, bool *seen) {
    size_t at;
    for (at = 0; at < got; at++) {
        if (*seen && ctx->views[at].count != 0) return ctx->views[at].count;
        if (ctx->views[at].entry == entry) *seen = true;
    }
    return 0;
}

uint32_t ledgertool_count_after_entry(ledgertool_ctx_t *ctx, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    ledger_filter_t filter;
    size_t skip = 0, matched = 0, got;
    bool seen = false;
    if (record == NULL) return 0;
    filter = lines_from(record->night, LEDGER_NIGHT_MAX);
    do {
        uint32_t count;
        got = page(ctx, &filter, skip, &matched);
        count = count_in_page(ctx, got, entry, &seen);
        if (count != 0) return count;
        skip += got;
    } while (got > 0 && skip < matched);
    return 0;
}

uint32_t ledgertool_first_count_after(const ledgertool_ctx_t *ctx, int32_t night) {
    ledger_count_view_t view;
    size_t matched = 0;
    if (night >= LEDGER_NIGHT_MAX) return 0;
    if (ledger_counts_between(ctx->ledger, night + 1, LEDGER_NIGHT_MAX, 0, &view, 1, &matched) != 1) return 0;
    return view.count;
}

int32_t ledgertool_last_night_not_voided(const ledgertool_ctx_t *ctx) {
    const ledger_count_t *count = ledger_count(ctx->ledger, ledger_last_count(ctx->ledger, LEDGER_NIGHT_MAX));
    int32_t last = count == NULL ? 0 : count->night;
    uint32_t entry;
    for (entry = 1; entry <= ctx->ledger->n_entries && entry <= LEDGER_ENTRIES_CAP; entry++) {
        const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
        if ((record->flags & LEDGER_FLAG_VOIDED) == 0 && record->night > last) last = record->night;
    }
    return last;
}
