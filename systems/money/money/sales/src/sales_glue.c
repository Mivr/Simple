#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/sales/src/sales_glue.h"

static void sales_thunk_put_receipt(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    sales_on_put_receipt(view, head, &event, out);
}

static void sales_thunk_put_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    sales_on_put_taken_up_to(view, head, &event, out);
}

static const ev_emit sales_put_receipt_emits[] = {
    {.kind = MONEY_SALES_NIGHT_TOTALS_DROPPED, .most = 1, .entry = &money_sales_night_totals_dropped_entry},
    {.kind = MONEY_SALES_RECEIPT_SET, .most = 1, .entry = &money_sales_receipt_set_entry},
    {.kind = MONEY_SALES_REJECTED, .most = 1, .entry = &money_sales_rejected_entry},
    {.kind = MONEY_SALES_NIGHT_FIGURES, .most = SALES_FIGURES_PER_RECEIPT, .entry = &money_sales_night_figures_entry},
};

static const ev_emit sales_put_taken_up_to_emits[] = {
    {.kind = MONEY_SALES_TAKEN_UP_TO, .most = 1, .entry = &money_sales_taken_up_to_entry},
    {.kind = MONEY_SALES_REJECTED, .most = 1, .entry = &money_sales_rejected_entry},
    {.kind = MONEY_SALES_NIGHT_FIGURES, .most = SALES_FIGURES_PER_MARK, .entry = &money_sales_night_figures_entry},
};

static const ev_handler sales_handlers[] = {
    {.kind = MONEY_SALES_PUT_RECEIPT, .least = sizeof(money_sales_receipt), .entry = &money_sales_put_receipt_entry,
     .handle = sales_thunk_put_receipt, .emits = sales_put_receipt_emits,
     .emit_count = sizeof sales_put_receipt_emits / sizeof sales_put_receipt_emits[0]},
    {.kind = MONEY_SALES_PUT_TAKEN_UP_TO, .least = sizeof(money_sales_mark), .entry = &money_sales_put_taken_up_to_entry,
     .handle = sales_thunk_put_taken_up_to, .emits = sales_put_taken_up_to_emits,
     .emit_count = sizeof sales_put_taken_up_to_emits / sizeof sales_put_taken_up_to_emits[0]},
};

static const ev_read sales_reads[] = {
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
};

const ev_module sales_module = {
    .name = "money.sales",
    .handlers = sales_handlers,
    .handler_count = sizeof sales_handlers / sizeof sales_handlers[0],
    .reads = sales_reads,
    .read_count = sizeof sales_reads / sizeof sales_reads[0],
    .state_bytes = 0,
};

const money_sales_shared_sales *sales_read_sales_shared(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_sales_shared_sales));
}

bool sales_emit_receipt_set(ev_out *out, const money_sales_receipt *event) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_RECEIPT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sales_emit_night_totals_dropped(ev_out *out, const money_sales_night_totals *event) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_NIGHT_TOTALS_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sales_emit_taken_up_to(ev_out *out, const money_sales_mark *event) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_TAKEN_UP_TO, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool sales_emit_rejected(ev_out *out, const money_sales_rejected *event) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *sales_emit_night_figures(ev_out *out, const money_sales_night_figures *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_SALES_NIGHT_FIGURES, MONEY_FIGURES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
