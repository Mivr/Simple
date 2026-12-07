#include <string.h>

#include "systems/money/money/sales/src/sales_glue.h"
#include "systems/money/money/sales/src/sales_night.h"

static uint8_t refusal_of(const money_sales_shared_sales *part, const money_sales_receipt *receipt,
                          const money_sales_shared_kept *kept) {
    uint8_t problem = sales_receipt_problem(receipt);
    if (problem != SALES_VALID) return problem;
    if (kept == NULL && receipt->night <= money_sales_shared_frozen_up_to(part)) return MONEY_SALES_SHARED_REJECT_TOO_OLD;
    if (money_sales_shared_night_of(part, receipt->night) == NULL && money_sales_shared_nights_full(part)) {
        return MONEY_SALES_REJECT_FULL;
    }
    return SALES_VALID;
}

static void reject(ev_out *out, const money_sales_receipt *receipt, uint8_t reason) {
    money_sales_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.receipt = receipt->receipt;
    rejected.night = receipt->night;
    rejected.command = MONEY_SALES_COMMAND_RECEIPT;
    rejected.reason = reason;
    (void)sales_emit_rejected(out, &rejected);
}

static bool drop_totals_of(const money_sales_shared_sales *part, int32_t night, ev_out *out) {
    const money_sales_shared_night *record = money_sales_shared_night_of(part, night);
    money_sales_night_totals dropped;
    if (record == NULL || record->source != MONEY_SOURCE_TOTALS) return true;
    memset(&dropped, 0, sizeof dropped);
    dropped.night = night;
    dropped.bar_cents = sales_total_in_range(record->bar_cents);
    dropped.door_cents = sales_total_in_range(record->door_cents);
    return sales_emit_night_totals_dropped(out, &dropped);
}

typedef struct sales_step {
    const money_sales_shared_sales *part;
    const money_sales_shared_kept *kept;
    const money_sales_receipt *receipt;
} sales_step;

static void publish_night(const sales_step *step, int32_t night, ev_out *out) {
    sales_change change;
    if (!sales_change_open(&change, step->part, night, money_sales_shared_taken_up_to(step->part))) return;
    sales_change_withdraw(&change, step->kept);
    sales_change_add(&change, step->receipt);
    if (sales_change_differs(&change)) sales_change_publish(&change, out);
}

static void publish_nights(const sales_step *step, ev_out *out) {
    if (step->kept != NULL && step->kept->night != step->receipt->night) publish_night(step, step->kept->night, out);
    publish_night(step, step->receipt->night, out);
}

void sales_on_put_receipt(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out) {
    const money_sales_shared_sales *part = sales_read_sales_shared(view);
    money_sales_receipt receipt = *event;
    const money_sales_shared_kept *kept;
    uint8_t refusal;
    (void)head;
    if (part == NULL) return;
    sales_normalise(&receipt);
    kept = money_sales_shared_receipt(part, receipt.receipt);
    refusal = refusal_of(part, &receipt, kept);
    if (refusal != SALES_VALID) {
        reject(out, &receipt, refusal);
        return;
    }
    if (kept != NULL && sales_kept_matches(kept, &receipt)) return;
    if (!drop_totals_of(part, receipt.night, out) || !sales_emit_receipt_set(out, &receipt)) return;
    publish_nights(&(sales_step){.part = part, .kept = kept, .receipt = &receipt}, out);
}
