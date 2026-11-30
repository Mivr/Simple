#include "systems/club/bank/banktool/src/banktool_internal.h"

typedef struct {
    uint32_t first;
    size_t listed;
    size_t suggestions_bytes;
    size_t heading_bytes;
    size_t limit;
} unmatched_page_t;

static const banktool_noun_t receipts_noun = {"more receipt without a Viva payment not shown.",
                                              "more receipts without a Viva payment not shown."};

static uint32_t next_unpaired(const cardpay_match_t *match, uint32_t from) {
    while (from < match->viva_sales && match->viva_pair[from] != 0) from++;
    return from;
}

static uint32_t skip_unpaired(const cardpay_match_t *match, uint32_t offset) {
    uint32_t position = next_unpaired(match, 0), skipped;
    for (skipped = 0; skipped < offset && position < match->viva_sales; skipped++) position = next_unpaired(match, position + 1u);
    return position;
}

static void put_payment(core_buf_t *text, const cardpay_sale_t *sale) {
    banktool_put(text, "- ");
    banktool_put_time(text, sale->ins_utc);
    core_buf_put_char(text, ' ');
    banktool_put_cents(text, sale->amount_cents);
    banktool_put(text, " terminal ");
    banktool_put_u64(text, sale->terminal);
    banktool_put(text, " payment ");
    banktool_put_uuid(text, sale->sale_id);
    core_buf_put_char(text, '\n');
}

static void put_suggestion(core_buf_t *text, const cardpay_sale_t *sale) {
    banktool_put(text, "- ");
    banktool_put_cents(text, sale->amount_cents);
    banktool_put(text, " for the payment at ");
    banktool_put_time(text, sale->ins_utc);
    banktool_put(text, ": if it was a tip, one tip line of ");
    banktool_put_cents(text, sale->amount_cents);
    banktool_put_line(text, " paid by card; if drinks were sold, the drinks at their menu prices, once the owner says "
                            "what was sold.");
}

static void put_receipt(core_buf_t *text, const sales_kept_t *receipt) {
    banktool_put(text, "- ");
    banktool_put_time(text, receipt->complete_utc);
    core_buf_put_char(text, ' ');
    banktool_put_cents(text, receipt->card_cents);
    banktool_put(text, " receipt ");
    banktool_put_u64(text, receipt->receipt);
    core_buf_put_char(text, '\n');
}

static void put_heading(core_buf_t *text, const cardpay_match_t *match) {
    banktool_put(text, "Suggested lines to ring up on the bar till ");
    banktool_put(text, "(a receipt rung up now carries today's date; night ");
    banktool_put_date(text, match->night);
    banktool_put(text, " keeps its own record)");
    if (match->viva_final == 0 || match->fiscal_final == 0) {
        banktool_put(text, " (the night is not final; this may change)");
    }
    banktool_put_line(text, ":");
}

static void put_left(core_buf_t *text, const char *label, uint32_t count, int64_t cents) {
    banktool_put(text, label);
    banktool_put_u64(text, count);
    banktool_put(text, ", ");
    banktool_put_cents(text, cents);
    banktool_put_line(text, ".");
}

static size_t payment_bytes(core_buf_t *text, const cardpay_sale_t *sale) {
    size_t mark = core_buf_len(text), bytes;
    put_payment(text, sale);
    put_suggestion(text, sale);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static size_t suggestion_bytes(core_buf_t *text, const cardpay_sale_t *sale) {
    size_t mark = core_buf_len(text), bytes;
    put_suggestion(text, sale);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static size_t left_bytes(core_buf_t *text, const cardpay_match_t *match) {
    size_t mark = core_buf_len(text), bytes;
    put_left(text, "Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static size_t heading_bytes(core_buf_t *text, const cardpay_match_t *match) {
    size_t mark = core_buf_len(text), bytes;
    if (match->viva_left == 0) return 0;
    put_heading(text, match);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static void plan_page(core_buf_t *text, const cardpay_match_t *match, unmatched_page_t *page) {
    size_t used = core_buf_len(text) + left_bytes(text, match) + heading_bytes(text, match);
    uint32_t position;
    for (position = page->first; position < match->viva_sales; position = next_unpaired(match, position + 1u)) {
        size_t bytes = payment_bytes(text, match->viva[position]);
        if (used + bytes > page->limit) break;
        used += bytes;
        page->suggestions_bytes += suggestion_bytes(text, match->viva[position]);
        page->listed++;
    }
}

static void put_payments(core_buf_t *text, const cardpay_match_t *match, const unmatched_page_t *page,
                         bool suggestions) {
    uint32_t position = page->first;
    size_t written;
    for (written = 0; written < page->listed; written++) {
        if (suggestions) {
            put_suggestion(text, match->viva[position]);
        } else {
            put_payment(text, match->viva[position]);
        }
        position = next_unpaired(match, position + 1u);
    }
}

static void put_receipts(core_buf_t *text, const cardpay_match_t *match, size_t limit) {
    uint32_t position, shown = 0;
    put_left(text, "Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    for (position = 0; position < match->fiscal_receipts; position++) {
        size_t mark = core_buf_len(text);
        if (match->fiscal_pair[position] != 0) continue;
        put_receipt(text, match->fiscal[position]);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            break;
        }
        shown++;
    }
    if (shown == match->fiscal_left) return;
    banktool_put_count(text, match->fiscal_left - shown, receipts_noun);
    core_buf_put_char(text, '\n');
}

void banktool_write_unmatched(banktool_run_t *run, uint32_t offset, size_t start, core_buf_t *text) {
    const cardpay_match_t *match = &run->ctx->match;
    unmatched_page_t page = {skip_unpaired(match, offset), 0, 0, 0, banktool_limit(start)};
    put_left(text, "Viva payments without a receipt: ", match->viva_left, match->viva_left_cents);
    plan_page(text, match, &page);
    put_payments(text, match, &page, false);
    page.heading_bytes = heading_bytes(text, match);
    put_receipts(text, match, page.limit - page.suggestions_bytes - page.heading_bytes);
    if (match->viva_left > 0) {
        put_heading(text, match);
        put_payments(text, match, &page, true);
    }
    if ((size_t)offset + page.listed < match->viva_left) {
        banktool_put_not_shown(text, match->viva_left - offset - page.listed, offset + page.listed);
    }
}
