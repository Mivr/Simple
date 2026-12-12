#include "systems/money/invoices/watch/src/watch_inner.h"

void watch_on_payment_set(const ev_view *view, const ev_head *head, const invoices_payment_set *event, ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}

void watch_on_payreq_added(const ev_view *view, const ev_head *head, const bank_payreq_added *event, ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}

void watch_on_payment_marked(const ev_view *view, const ev_head *head, const bank_payreq_payment_marked *event,
                             ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}

void watch_on_cancel_recorded(const ev_view *view, const ev_head *head, const bank_payreq_cancel_recorded *event,
                              ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}

void watch_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event,
                          ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}

void watch_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event,
                           ev_out *out) {
    (void)head;
    (void)event;
    watch_post_lifted(view, out);
}
