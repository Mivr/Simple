#include <stddef.h>
#include <string.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static void view_categories_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_answered_categories event;
    memcpy(&event, payload, sizeof event);
    view_categories_on_answered(view, head, &event, out);
}

static const ev_emit view_categories_answered_emits[] = {
    {.kind = POS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_categories_handlers[] = {
    {.kind = POS_ANSWERED_CATEGORIES, .least = sizeof(pos_answered_categories), .entry = &pos_answered_categories_entry,
     .handle = view_categories_thunk_answered, .emits = view_categories_answered_emits,
     .emit_count = sizeof view_categories_answered_emits / sizeof view_categories_answered_emits[0]},
};

static const ev_read view_categories_reads[] = {
    {.selector = "pos.menu", .bytes = sizeof(items_menu)},
};

const ev_module view_categories_module = {
    .name = "pos.view_categories",
    .handlers = view_categories_handlers,
    .handler_count = sizeof view_categories_handlers / sizeof view_categories_handlers[0],
    .reads = view_categories_reads,
    .read_count = sizeof view_categories_reads / sizeof view_categories_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_categories_scratch),
};

unsigned char *view_categories_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const items_menu *view_categories_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(items_menu));
}
