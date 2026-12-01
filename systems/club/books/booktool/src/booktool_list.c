#include <limits.h>

#include "systems/club/books/booktool/src/booktool_match.h"

static const booktool_noun_t line_noun = {"line", "lines"};

static const booktool_noun_t entry_noun = {"entry", "entries"};

typedef struct {
    size_t count;
    int64_t in_cents;
    int64_t out_cents;
    size_t open_count;
    int64_t open_cents;
    size_t listed;
} booktool_totals_t;

typedef struct {
    size_t skipped;
    size_t shown;
    bool cut;
} booktool_page_t;

static bool listed(const booktool_run_t *run, const booktool_range_t *range, uint8_t kind, uint32_t ref) {
    if (range->show == BOOKTOOL_SHOW_ALL) return true;
    return booktool_settled(run, kind, ref) == (range->show == BOOKTOOL_SHOW_MATCHED);
}

static void count_item(const booktool_run_t *run, const booktool_range_t *range, uint8_t kind, uint32_t ref,
                       booktool_totals_t *totals) {
    int64_t amount = kind == RECON_LINE ? booktool_line_euro(run, ref) : booktool_cash_signed(run, ref);
    if (listed(run, range, kind, ref)) totals->listed++;
    if (booktool_voided(run, kind, ref)) return;
    totals->count++;
    if (amount > 0) totals->in_cents += amount;
    if (amount < 0) totals->out_cents += amount;
    if (booktool_settled(run, kind, ref)) return;
    totals->open_count++;
    totals->open_cents += booktool_magnitude(booktool_open(run, kind, ref));
}

static bool line_in(const bankbook_line_t *line, const booktool_range_t *range) {
    if (line == NULL || line->booked_day < range->from_day || line->booked_day > range->to_day) return false;
    return range->account == 0 || line->account == range->account;
}

static booktool_totals_t bank_totals(const booktool_run_t *run, const booktool_range_t *range) {
    booktool_totals_t totals = {0, 0, 0, 0, 0, 0};
    uint32_t line;
    for (line = 1; line <= run->book->n_lines && line <= BANKBOOK_LINES_CAP; line++) {
        if (line_in(bankbook_line(run->book, line), range)) count_item(run, range, RECON_LINE, line, &totals);
    }
    return totals;
}

static booktool_totals_t cash_totals(const booktool_run_t *run, const booktool_range_t *range) {
    booktool_totals_t totals = {0, 0, 0, 0, 0, 0};
    booktool_cash_at_t at = {INT32_MIN, 0};
    while (booktool_next_cash(run, range->from_day, range->to_day, &at)) {
        count_item(run, range, RECON_CASH, at.entry, &totals);
    }
    return totals;
}

static void put_totals(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range,
                       const booktool_totals_t *totals) {
    bool bank = range->source == BOOKTOOL_FROM_BANK;
    booktool_put(text, bank ? "Bank lines " : "Cash entries ");
    booktool_put_range(text, range);
    booktool_put_of_label(text, run, range->account);
    booktool_put(text, ": ");
    booktool_put_count(text, totals->count, bank ? line_noun : entry_noun);
    booktool_put(text, ", in ");
    booktool_put_euro(text, totals->in_cents);
    booktool_put(text, ", out ");
    booktool_put_euro(text, totals->out_cents);
    if (run->recon != NULL) {
        booktool_put(text, bank ? "; unmatched " : "; unexplained ");
        core_buf_put_u64(text, totals->open_count);
        booktool_put(text, ", ");
        booktool_put_euro(text, totals->open_cents);
    }
    booktool_put_line(text, ".");
}

static void show_item(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range, uint8_t kind,
                      uint32_t ref, booktool_page_t *page) {
    size_t mark = core_buf_len(text);
    if (page->cut || !listed(run, range, kind, ref)) return;
    if (page->skipped < range->offset) {
        page->skipped++;
        return;
    }
    booktool_put_money_line(text, run, kind, ref);
    if (booktool_cut(text, mark)) {
        page->cut = true;
        return;
    }
    page->shown++;
}

static void show_bank(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range,
                      booktool_page_t *page) {
    size_t skip = 0, written, matched = 0, position;
    do {
        written = bankbook_lines_between(run->book, range->account, range->from_day, range->to_day, skip,
                                         run->ctx->lines, BOOKTOOL_PAGE_LINES, &matched);
        for (position = 0; position < written && !page->cut; position++) {
            show_item(text, run, range, RECON_LINE, run->ctx->lines[position], page);
        }
        skip += written;
    } while (written == BOOKTOOL_PAGE_LINES && !page->cut);
}

static void show_cash(core_buf_t *text, const booktool_run_t *run, const booktool_range_t *range,
                      booktool_page_t *page) {
    booktool_cash_at_t at = {INT32_MIN, 0};
    while (!page->cut && booktool_next_cash(run, range->from_day, range->to_day, &at)) {
        show_item(text, run, range, RECON_CASH, at.entry, page);
    }
}

static void put_none(core_buf_t *text, const booktool_range_t *range) {
    if (range->show == BOOKTOOL_SHOW_ALL) return;
    booktool_put(text, range->show == BOOKTOOL_SHOW_MATCHED ? "No matched " : "No unmatched ");
    booktool_put_line(text, range->source == BOOKTOOL_FROM_BANK ? "lines." : "entries.");
}

bool booktool_list_lines(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    static const char *const names[] = {"month", "from_date", "to_date", "account", "source", "status", "offset"};
    booktool_range_t range;
    booktool_totals_t totals;
    booktool_page_t page = {0, 0, false};
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (!booktool_read_range(run, args, &range, text)) return false;
    totals = range.source == BOOKTOOL_FROM_BANK ? bank_totals(run, &range) : cash_totals(run, &range);
    put_totals(text, run, &range, &totals);
    if (range.source == BOOKTOOL_FROM_BANK) {
        show_bank(text, run, &range, &page);
    } else {
        show_cash(text, run, &range, &page);
    }
    if (page.shown == 0 && !page.cut) put_none(text, &range);
    if (page.cut) booktool_put_not_shown(text, totals.listed - range.offset - page.shown, range.offset + page.shown);
    return true;
}
