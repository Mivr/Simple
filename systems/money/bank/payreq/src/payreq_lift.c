#include "systems/money/bank/payreq/src/payreq_inner.h"

void payreq_on_cardpay_sale_set(const ev_view *view, const ev_head *head, const bank_cardpay_sale *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_cardpay_taken_up_to(const ev_view *view, const ev_head *head, const bank_cardpay_mark *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_cardpay_rejected(const ev_view *view, const ev_head *head, const bank_cardpay_rejected *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_night_totals_set(const ev_view *view, const ev_head *head, const money_sales_night_totals *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_night_totals_dropped(const ev_view *view, const ev_head *head, const money_sales_night_totals *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_sales_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}

void payreq_on_sales_rejected(const ev_view *view, const ev_head *head, const money_sales_rejected *event, ev_out *out) {
    (void)head;
    (void)event;
    payreq_post_lifted(view, out);
}
