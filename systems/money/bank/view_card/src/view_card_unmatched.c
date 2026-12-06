#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

static const words_noun view_card_receipts = {"more receipt without a Viva payment not shown.",
                                                  "more receipts without a Viva payment not shown."};

static uint32_t view_card_sales_of(const cardpay_match *match) {
    return match->viva_sales > CARDPAY_NIGHT_SALES_MAX ? (uint32_t)CARDPAY_NIGHT_SALES_MAX : match->viva_sales;
}

static uint32_t view_card_receipts_of(const cardpay_match *match) {
    return match->fiscal_receipts > CARDPAY_NIGHT_RECEIPTS_MAX ? (uint32_t)CARDPAY_NIGHT_RECEIPTS_MAX
                                                                : match->fiscal_receipts;
}

static uint32_t view_card_next_unpaired(const cardpay_match *match, uint32_t from) {
    uint32_t sales = view_card_sales_of(match);
    while (from < sales && match->viva_pair[from] != 0) from++;
    return from;
}

static uint32_t view_card_skip_unpaired(const cardpay_match *match, uint32_t offset) {
    uint32_t position = view_card_next_unpaired(match, 0);
    uint32_t sales = view_card_sales_of(match);
    for (uint32_t skipped = 0; skipped < offset && position < sales; skipped++) {
        position = view_card_next_unpaired(match, position + 1u);
    }
    return position;
}

static void view_card_put_payment(rows *builder, const bank_cardpay_sale *sale) {
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "- ");
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(sale->ins_utc), VIEW_CARD_UTC_OFFSET_S);
    rows_literal(builder, " ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, sale->amount_cents);
    rows_literal(builder, " terminal ");
    rows_unsigned(builder, VIEW_CARD_KEY_TERMINAL, sale->terminal);
    rows_literal(builder, " payment ");
    words_put_uuid(builder, VIEW_CARD_KEY_ID, sale->sale_id);
    rows_literal(builder, "\n");
}

static void view_card_put_suggestion(rows *builder, const bank_cardpay_sale *sale) {
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "- ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, sale->amount_cents);
    rows_literal(builder, " for the payment at ");
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(sale->ins_utc), VIEW_CARD_UTC_OFFSET_S);
    rows_literal(builder, ": if it was a tip, one tip line of ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, sale->amount_cents);
    rows_literal(builder, " paid by card; if drinks were sold, the drinks at their menu prices, once the owner says what was sold.\n");
}

static void view_card_put_receipt(rows *builder, const money_sales_shared_kept *receipt) {
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "- ");
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(receipt->complete_utc), VIEW_CARD_UTC_OFFSET_S);
    rows_literal(builder, " ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, receipt->card_cents);
    rows_literal(builder, " receipt ");
    rows_unsigned(builder, VIEW_CARD_KEY_ID, receipt->receipt);
    rows_literal(builder, "\n");
}

static void view_card_put_heading(rows *builder, const cardpay_match *match) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, "Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night ");
    words_put_date(builder, VIEW_CARD_KEY_DATE, match->night);
    rows_literal(builder, " keeps its own record)");
    if (match->viva_final == 0 || match->fiscal_final == 0) rows_literal(builder, " (the night is not final; this may change)");
    rows_literal(builder, ":\n");
}

static void view_card_put_left(rows *builder, const char *label, uint32_t count, int64_t cents) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, label);
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, count);
    rows_literal(builder, ", ");
    words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, cents);
    rows_literal(builder, ".\n");
}

static void view_card_put_receipts_left(rows *builder, const cardpay_match *match) {
    view_card_put_left(builder, "Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
}

static uint32_t view_card_payment_bytes(rows *builder, const bank_cardpay_sale *sale) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_card_put_payment(builder, sale);
    view_card_put_suggestion(builder, sale);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static uint32_t view_card_suggestion_bytes(rows *builder, const bank_cardpay_sale *sale) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_card_put_suggestion(builder, sale);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static uint32_t view_card_left_bytes(rows *builder, const cardpay_match *match) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_card_put_receipts_left(builder, match);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static uint32_t view_card_heading_bytes(rows *builder, const cardpay_match *match) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    if (match->viva_left == 0) return 0;
    view_card_put_heading(builder, match);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static void view_card_plan_page(rows *builder, const cardpay_match *match, view_card_page *page) {
    uint32_t used = rows_shown(builder) + view_card_left_bytes(builder, match) + view_card_heading_bytes(builder, match);
    uint32_t sales = view_card_sales_of(match);
    for (uint32_t position = page->first; position < sales; position = view_card_next_unpaired(match, position + 1u)) {
        uint32_t bytes = view_card_payment_bytes(builder, match->viva[position]);
        if (used + bytes > page->limit) break;
        used += bytes;
        page->suggestions_bytes += view_card_suggestion_bytes(builder, match->viva[position]);
        page->listed++;
    }
}

static void view_card_put_payments(rows *builder, const cardpay_match *match, const view_card_page *page, bool suggestions) {
    uint32_t position = page->first;
    for (uint32_t written = 0; written < page->listed; written++) {
        if (suggestions) {
            view_card_put_suggestion(builder, match->viva[position]);
        } else {
            view_card_put_payment(builder, match->viva[position]);
        }
        position = view_card_next_unpaired(match, position + 1u);
    }
}

static void view_card_put_receipts(rows *builder, const cardpay_match *match, uint32_t limit) {
    uint32_t shown = 0;
    uint32_t receipts = view_card_receipts_of(match);
    view_card_put_receipts_left(builder, match);
    for (uint32_t position = 0; position < receipts; position++) {
        rows mark = *builder;
        if (match->fiscal_pair[position] != 0) continue;
        view_card_put_receipt(builder, match->fiscal[position]);
        if (rows_shown(builder) > limit) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    if (shown >= match->fiscal_left) return;
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, match->fiscal_left - shown, &view_card_receipts);
    rows_literal(builder, "\n");
}

void view_card_put_unmatched(rows *builder, const view_card_subject *subject, uint32_t start) {
    const cardpay_match *match = &subject->scratch->match;
    uint32_t offset = subject->answered->offset;
    view_card_page page = {.first = view_card_skip_unpaired(match, offset), .limit = bank_lines_limit(start)};
    uint32_t heading = 0;
    view_card_put_left(builder, "Viva payments without a receipt: ", match->viva_left, match->viva_left_cents);
    view_card_plan_page(builder, match, &page);
    view_card_put_payments(builder, match, &page, false);
    heading = view_card_heading_bytes(builder, match);
    view_card_put_receipts(builder, match, view_card_budget_after(page.limit, page.suggestions_bytes, heading));
    if (match->viva_left > 0) {
        view_card_put_heading(builder, match);
        view_card_put_payments(builder, match, &page, true);
    }
    if ((uint64_t)offset + page.listed < match->viva_left) {
        bank_lines_put_not_shown(builder, match->viva_left - offset - page.listed, (uint64_t)offset + page.listed);
    }
}
