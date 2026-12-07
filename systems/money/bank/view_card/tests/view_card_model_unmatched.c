#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"

typedef struct page {
    uint32_t first;
    size_t listed;
    size_t suggestions_bytes;
    size_t limit;
} page;

static uint32_t next_unpaired(const cardpay_match *match, uint32_t from) {
    while (from < match->viva_sales && match->viva_pair[from] != 0) from++;
    return from;
}

static uint32_t skip_unpaired(const cardpay_match *match, uint32_t offset) {
    uint32_t position = next_unpaired(match, 0);
    for (uint32_t skipped = 0; skipped < offset && position < match->viva_sales; skipped++) {
        position = next_unpaired(match, position + 1u);
    }
    return position;
}

static void put_payment(const bank_cardpay_sale *sale) {
    view_card_model_put("- ");
    model_time(sale->ins_utc);
    view_card_model_put(" ");
    view_card_model_eur(sale->amount_cents);
    view_card_model_put(" terminal ");
    model_u64(sale->terminal);
    view_card_model_put(" payment ");
    model_uuid(sale->sale_id);
    view_card_model_put("\n");
}

static void put_suggestion(const bank_cardpay_sale *sale) {
    view_card_model_put("- ");
    view_card_model_eur(sale->amount_cents);
    view_card_model_put(" for the payment at ");
    model_time(sale->ins_utc);
    view_card_model_put(": if it was a tip, one tip line of ");
    view_card_model_eur(sale->amount_cents);
    view_card_model_put(" paid by card; if drinks were sold, the drinks at their menu prices, once the owner says what was sold.\n");
}

static void put_receipt(const money_sales_shared_kept *receipt) {
    view_card_model_put("- ");
    model_time(receipt->complete_utc);
    view_card_model_put(" ");
    view_card_model_eur(receipt->card_cents);
    view_card_model_put(" receipt ");
    model_u64(receipt->receipt);
    view_card_model_put("\n");
}

static void put_heading(const cardpay_match *match) {
    view_card_model_put("Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night ");
    model_date(match->night);
    view_card_model_put(" keeps its own record)");
    if (match->viva_final == 0 || match->fiscal_final == 0) view_card_model_put(" (the night is not final; this may change)");
    view_card_model_put(":\n");
}

static void put_left(const char *label, uint32_t count, int64_t cents) {
    view_card_model_put(label);
    model_u64(count);
    view_card_model_put(", ");
    view_card_model_eur(cents);
    view_card_model_put(".\n");
}

static size_t payment_bytes(const bank_cardpay_sale *sale) {
    size_t mark = model_length();
    size_t bytes;
    put_payment(sale);
    put_suggestion(sale);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t suggestion_bytes(const bank_cardpay_sale *sale) {
    size_t mark = model_length();
    size_t bytes;
    put_suggestion(sale);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t left_bytes(const cardpay_match *match) {
    size_t mark = model_length();
    size_t bytes;
    put_left("Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t heading_bytes(const cardpay_match *match) {
    size_t mark = model_length();
    size_t bytes;
    if (match->viva_left == 0) return 0;
    put_heading(match);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static void plan_page(const cardpay_match *match, page *held) {
    size_t used = model_length() + left_bytes(match) + heading_bytes(match);
    for (uint32_t position = held->first; position < match->viva_sales; position = next_unpaired(match, position + 1u)) {
        size_t bytes = payment_bytes(match->viva[position]);
        if (used + bytes > held->limit) break;
        used += bytes;
        held->suggestions_bytes += suggestion_bytes(match->viva[position]);
        held->listed++;
    }
}

static void put_payments(const cardpay_match *match, const page *held, bool suggestions) {
    uint32_t position = held->first;
    for (size_t written = 0; written < held->listed; written++) {
        if (suggestions) put_suggestion(match->viva[position]);
        else put_payment(match->viva[position]);
        position = next_unpaired(match, position + 1u);
    }
}

static void put_receipts(const cardpay_match *match, size_t limit) {
    uint32_t shown = 0;
    put_left("Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    for (uint32_t position = 0; position < match->fiscal_receipts; position++) {
        size_t mark = model_length();
        if (match->fiscal_pair[position] != 0) continue;
        put_receipt(match->fiscal[position]);
        if (model_length() > limit) {
            model_truncate(mark);
            break;
        }
        shown++;
    }
    if (shown >= match->fiscal_left) return;
    model_count(match->fiscal_left - shown, "more receipt without a Viva payment not shown.",
                "more receipts without a Viva payment not shown.");
    view_card_model_put("\n");
}

void model_unmatched(const cardpay_match *match, uint32_t offset, size_t start) {
    page held = {skip_unpaired(match, offset), 0, 0, model_limit(start)};
    size_t heading;
    put_left("Viva payments without a receipt: ", match->viva_left, match->viva_left_cents);
    plan_page(match, &held);
    put_payments(match, &held, false);
    heading = heading_bytes(match);
    put_receipts(match, held.limit - held.suggestions_bytes - heading);
    if (match->viva_left > 0) {
        put_heading(match);
        put_payments(match, &held, true);
    }
    if ((size_t)offset + held.listed < match->viva_left) {
        model_u64(match->viva_left - offset - held.listed);
        view_card_model_put(" more not shown; call again with offset ");
        model_u64((uint64_t)offset + held.listed);
        view_card_model_put(".\n");
    }
}
