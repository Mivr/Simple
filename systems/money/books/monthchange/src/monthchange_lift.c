#include "systems/money/books/monthchange/src/monthchange_inner.h"

void monthchange_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event,
                                ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event,
                                 ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_file_added(const ev_view *view, const ev_head *head, const invoices_file_added *event,
                               ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_reading_set(const ev_view *view, const ev_head *head, const invoices_reading_set *event,
                                ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_corrected(const ev_view *view, const ev_head *head, const invoices_corrected *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_marked(const ev_view *view, const ev_head *head, const invoices_marked *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_payment_set(const ev_view *view, const ev_head *head, const invoices_payment_set *event,
                                ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event,
                                ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_night_totals(const ev_view *view, const ev_head *head, const money_sales_night_totals *event,
                                 ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_event_removed(const ev_view *view, const ev_head *head, const calendar_drop_event *event,
                                  ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event,
                                     ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_position_set(const ev_view *view, const ev_head *head, const staff_position *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_defaults_set(const ev_view *view, const ev_head *head, const staff_defaults *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_row_set(const ev_view *view, const ev_head *head, const staff_shift_row *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_row_dropped(const ev_view *view, const ev_head *head, const staff_row_drop *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}

void monthchange_on_event_frozen(const ev_view *view, const ev_head *head, const staff_frozen *event, ev_out *out) {
    (void)event;
    monthchange_post_lifted(view, head, out);
}
