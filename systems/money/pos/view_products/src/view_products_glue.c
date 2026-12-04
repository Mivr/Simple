#include <stddef.h>
#include <string.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static void view_products_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_answered_products event;
    memcpy(&event, payload, sizeof event);
    view_products_on_answered(view, head, &event, out);
}

static const ev_emit view_products_answered_emits[] = {
    {.kind = POS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_products_handlers[] = {
    {.kind = POS_ANSWERED_PRODUCTS, .least = sizeof(pos_answered_products), .entry = &pos_answered_products_entry,
     .handle = view_products_thunk_answered, .emits = view_products_answered_emits,
     .emit_count = sizeof view_products_answered_emits / sizeof view_products_answered_emits[0]},
};

static const ev_read view_products_reads[] = {
    {.selector = "pos.menu", .bytes = sizeof(items_menu)},
};

const ev_module view_products_module = {
    .name = "pos.view_products",
    .handlers = view_products_handlers,
    .handler_count = sizeof view_products_handlers / sizeof view_products_handlers[0],
    .reads = view_products_reads,
    .read_count = sizeof view_products_reads / sizeof view_products_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_products_scratch),
};

unsigned char *view_products_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const items_menu *view_products_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(items_menu));
}
