#include <stddef.h>
#include <string.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static void view_devices_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    books_answered event;
    memcpy(&event, payload, sizeof event);
    view_devices_on_answered(view, head, &event, out);
}

static const ev_emit view_devices_answered_emits[] = {
    {.kind = BOOKS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_devices_handlers[] = {
    {.kind = BOOKS_ANSWERED_DEVICES, .least = sizeof(books_answered), .entry = &books_answered_devices_entry,
     .handle = view_devices_thunk_answered, .emits = view_devices_answered_emits,
     .emit_count = sizeof view_devices_answered_emits / sizeof view_devices_answered_emits[0]},
};

static const ev_read view_devices_reads[] = {
    {.selector = "books.fiscal", .bytes = sizeof(fiscal_book)},
    {.selector = "books.months", .bytes = sizeof(monthend_months)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
};

const ev_module view_devices_module = {
    .name = "books.view_devices",
    .handlers = view_devices_handlers,
    .handler_count = sizeof view_devices_handlers / sizeof view_devices_handlers[0],
    .reads = view_devices_reads,
    .read_count = sizeof view_devices_reads / sizeof view_devices_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

unsigned char *view_devices_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BOOKS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const fiscal_book *view_devices_read_fiscal(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(fiscal_book));
}

const monthend_months *view_devices_read_months(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(monthend_months));
}

const money_sales_shared_sales *view_devices_read_sales(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(money_sales_shared_sales));
}
