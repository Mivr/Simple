#include <limits.h>
#include <string.h>

#include "systems/club/books/booktool/src/booktool_match.h"

static const booktool_noun_t item_noun = {"item", "items"};

typedef struct {
    size_t count;
    size_t certain;
} booktool_tally_t;

void booktool_items_start(booktool_items_t *items) {
    memset(items, 0, sizeof *items);
    items->cash.night = INT32_MIN;
}

static bool fetch(const booktool_run_t *run, const booktool_range_t *range, booktool_items_t *items) {
    size_t matched = 0;
    if (items->fetched_all) return false;
    items->written = bankbook_lines_between(run->book, range->account, range->from_day, range->to_day, items->skip,
                                            run->ctx->lines, BOOKTOOL_PAGE_LINES, &matched);
    items->skip += items->written;
    items->position = 0;
    items->fetched_all = items->written < BOOKTOOL_PAGE_LINES;
    return items->written > 0;
}

static bool next_line(const booktool_run_t *run, const booktool_range_t *range, booktool_items_t *items,
                      booktool_item_t *item) {
    while (items->position < items->written || fetch(run, range, items)) {
        uint32_t line = run->ctx->lines[items->position++];
        if (booktool_settled(run, RECON_LINE, line)) continue;
        item->item = line;
        item->source = BOOKTOOL_FROM_BANK;
        return true;
    }
    return false;
}

static bool next_entry(const booktool_run_t *run, const booktool_range_t *range, booktool_items_t *items,
                       booktool_item_t *item) {
    while (booktool_next_cash(run, range->from_day, range->to_day, &items->cash)) {
        const ledger_record_t *record = ledger_entry(run->ledger, items->cash.entry);
        if (record == NULL || record->direction != LEDGER_OUT) continue;
        if (booktool_settled(run, RECON_CASH, items->cash.entry)) continue;
        item->item = items->cash.entry;
        item->source = BOOKTOOL_FROM_CASH;
        return true;
    }
    return false;
}

bool booktool_next_item(const booktool_run_t *run, const booktool_range_t *range, booktool_items_t *items,
                        booktool_item_t *item) {
    item->n_candidates = 0;
    if (range->source == BOOKTOOL_FROM_CASH) return next_entry(run, range, items, item);
    return next_line(run, range, items, item);
}

static booktool_tally_t tally(const booktool_run_t *run, const booktool_range_t *range) {
    booktool_tally_t counts = {0, 0};
    booktool_items_t items;
    booktool_item_t item;
    booktool_items_start(&items);
    while (booktool_next_item(run, range, &items, &item)) {
        counts.count++;
        if (booktool_find_candidates(run, &item) && booktool_item_certain(&item)) counts.certain++;
    }
    return counts;
}

static void put_item(core_buf_t *text, const booktool_run_t *run, booktool_item_t *item) {
    size_t position;
    booktool_put_money_line(text, run, item->source == BOOKTOOL_FROM_BANK ? RECON_LINE : RECON_CASH, item->item);
    if (!booktool_find_candidates(run, item)) {
        booktool_put_line(text, "  -> no suggestion");
        return;
    }
    for (position = 0; position < item->n_candidates; position++) {
        booktool_put_candidate(text, run, item, &item->candidates[position]);
    }
}

static void put_items(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range, size_t total) {
    booktool_items_t items;
    booktool_item_t item;
    size_t seen = 0, shown = 0;
    booktool_items_start(&items);
    while (booktool_next_item(run, range, &items, &item)) {
        size_t mark = core_buf_len(text);
        if (seen++ < range->offset) continue;
        put_item(text, run, &item);
        if (booktool_cut(text, mark)) {
            booktool_put_not_shown(text, total - range->offset - shown, range->offset + shown);
            return;
        }
        shown++;
    }
}

bool booktool_suggest(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    static const char *const names[] = {"month", "account", "source", "offset"};
    booktool_range_t range;
    booktool_tally_t counts;
    if (!booktool_matching(run, text) || !booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (!booktool_read_range(run, args, &range, text)) return false;
    counts = tally(run, &range);
    booktool_put(text, "Suggestions ");
    booktool_put_month(text, range.month);
    booktool_put_of_label(text, run, range.account);
    booktool_put(text, ": ");
    booktool_put_count(text, counts.count, item_noun);
    booktool_put(text, ", ");
    core_buf_put_u64(text, counts.certain);
    booktool_put_line(text, " certain.");
    put_items(text, run, &range, counts.count);
    return true;
}
