#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

void monthcheck_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    (void)event;
    monthcheck_post_step(view, head, NULL, out);
}

void monthcheck_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event,
                                  ev_out *out) {
    (void)event;
    monthcheck_post_step(view, head, NULL, out);
}

void monthcheck_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event,
                               ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}

void monthcheck_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event,
                                ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}

void monthcheck_on_count_recorded(const ev_view *view, const ev_head *head, const money_ledger_count_recorded *event,
                                  ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}

void monthcheck_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event,
                               ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}

void monthcheck_on_night_totals(const ev_view *view, const ev_head *head, const money_sales_night_totals *event,
                                ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}

void monthcheck_on_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out) {
    (void)event;
    (void)head;
    monthcheck_post_lifted(view, out);
}
