#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

void labourwatch_on_contract_set(const ev_view *view, const ev_head *head, const staff_contract *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_role_set(const ev_view *view, const ev_head *head, const staff_role *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_approved(const ev_view *view, const ev_head *head, const staff_approval *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_planned_set(const ev_view *view, const ev_head *head, const staff_planned *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_position_set(const ev_view *view, const ev_head *head, const staff_position *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_defaults_set(const ev_view *view, const ev_head *head, const staff_defaults *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_row_set(const ev_view *view, const ev_head *head, const staff_shift_row *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_row_dropped(const ev_view *view, const ev_head *head, const staff_row_drop *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_event_frozen(const ev_view *view, const ev_head *head, const staff_frozen *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_event_removed(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_sales_night(const ev_view *view, const ev_head *head, const money_sales_night_figures *event, ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}

void labourwatch_on_device_set(const ev_view *view, const ev_head *head, const books_fiscal_device_set *event,
                               ev_out *out) {
    (void)head;
    (void)event;
    labourwatch_post_lifted(view, out);
}
