#include <stddef.h>
#include <string.h>

#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static void pos_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    pos_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit pos_ask_call_asked_emits[] = {
    {.kind = POS_REQUEST_ADD, .most = 1, .entry = &pos_request_add_entry},
    {.kind = POS_REQUEST_CHANGE, .most = 1, .entry = &pos_request_change_entry},
    {.kind = POS_REQUEST_CATEGORY_ADD, .most = 1, .entry = &pos_request_category_add_entry},
    {.kind = POS_REQUEST_CATEGORY_CHANGE, .most = 1, .entry = &pos_request_category_change_entry},
    {.kind = POS_REQUEST_CATEGORY_DISCARD, .most = 1, .entry = &pos_request_category_discard_entry},
    {.kind = POS_ANSWERED_PRODUCTS, .most = 1, .entry = &pos_answered_products_entry},
    {.kind = POS_ANSWERED_CATEGORIES, .most = 1, .entry = &pos_answered_categories_entry},
};

static const ev_handler pos_ask_handlers[] = {
    {.kind = POS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = pos_ask_thunk_call_asked, .emits = pos_ask_call_asked_emits,
     .emit_count = sizeof pos_ask_call_asked_emits / sizeof pos_ask_call_asked_emits[0]},
};

static const ev_read pos_ask_reads[] = {
    {.selector = "pos.menu", .bytes = sizeof(items_menu)},
};

const ev_module pos_ask_module = {
    .name = "pos.ask",
    .handlers = pos_ask_handlers,
    .handler_count = sizeof pos_ask_handlers / sizeof pos_ask_handlers[0],
    .reads = pos_ask_reads,
    .read_count = sizeof pos_ask_reads / sizeof pos_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(pos_ask_scratch),
};

bool pos_ask_emit_pos_request_add(ev_out *out, const pos_request_add *event) {
    unsigned char *payload = ev_reserve(out, POS_REQUEST_ADD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool pos_ask_emit_pos_request_change(ev_out *out, const pos_request_change *event) {
    unsigned char *payload = ev_reserve(out, POS_REQUEST_CHANGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool pos_ask_emit_pos_request_category_add(ev_out *out, const pos_request_category_add *event) {
    unsigned char *payload = ev_reserve(out, POS_REQUEST_CATEGORY_ADD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool pos_ask_emit_pos_request_category_change(ev_out *out, const pos_request_category_change *event) {
    unsigned char *payload = ev_reserve(out, POS_REQUEST_CATEGORY_CHANGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool pos_ask_emit_pos_request_category_discard(ev_out *out, const pos_request_category_discard *event) {
    unsigned char *payload = ev_reserve(out, POS_REQUEST_CATEGORY_DISCARD, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *pos_ask_emit_pos_answered_products(ev_out *out, const pos_answered_products *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_ANSWERED_PRODUCTS, POS_ASK_PRODUCTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *pos_ask_emit_pos_answered_categories(ev_out *out, const pos_answered_categories *event,
                                                    uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_ANSWERED_CATEGORIES, POS_ASK_CATEGORIES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const items_menu *pos_ask_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(items_menu));
}
