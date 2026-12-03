#include <stddef.h>
#include <string.h>

#include "systems/money/pos/changes/src/changes_glue.h"

static void changes_thunk_request_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_request_add event;
    memcpy(&event, payload, sizeof event);
    changes_on_request_add(view, head, &event, out);
}

static void changes_thunk_request_change(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_request_change event;
    memcpy(&event, payload, sizeof event);
    changes_on_request_change(view, head, &event, out);
}

static void changes_thunk_request_category_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_request_category_add event;
    memcpy(&event, payload, sizeof event);
    changes_on_request_category_add(view, head, &event, out);
}

static void changes_thunk_request_category_change(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_request_category_change event;
    memcpy(&event, payload, sizeof event);
    changes_on_request_category_change(view, head, &event, out);
}

static void changes_thunk_request_category_discard(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_request_category_discard event;
    memcpy(&event, payload, sizeof event);
    changes_on_request_category_discard(view, head, &event, out);
}

static void changes_thunk_change_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_change_done event;
    memcpy(&event, payload, sizeof event);
    changes_on_change_done(view, head, &event, out);
}

static void changes_thunk_change_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    changes_on_change_refused(view, head, &event, out);
}

static void changes_thunk_category_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_category_done event;
    memcpy(&event, payload, sizeof event);
    changes_on_category_done(view, head, &event, out);
}

static void changes_thunk_category_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    changes_on_category_refused(view, head, &event, out);
}

static void changes_thunk_put_category(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_put_category event;
    memcpy(&event, payload, sizeof event);
    changes_on_put_category(view, head, &event, out);
}

static void changes_thunk_put_category_name(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    changes_on_put_category_name(view, head, &event, out);
}

static void changes_thunk_categories_complete(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_categories_complete event;
    memcpy(&event, payload, sizeof event);
    changes_on_categories_complete(view, head, &event, out);
}

static const ev_emit changes_request_add_emits[] = {
    {.kind = POS_ITEM_DROPPED, .most = 1, .entry = &pos_item_dropped_entry},
    {.kind = POS_CHANGE_SET, .most = 1, .entry = &pos_change_set_entry},
    {.kind = POS_CHANGE_NAMED, .most = 1, .entry = &pos_change_named_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
    {.kind = POS_ANSWERED_PRODUCTS, .most = 1, .entry = &pos_answered_products_entry},
};

static const ev_emit changes_request_change_emits[] = {
    {.kind = POS_ITEM_DROPPED, .most = 1, .entry = &pos_item_dropped_entry},
    {.kind = POS_CHANGE_SET, .most = 1, .entry = &pos_change_set_entry},
    {.kind = POS_CHANGE_NAMED, .most = 1, .entry = &pos_change_named_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
    {.kind = POS_ANSWERED_PRODUCTS, .most = 1, .entry = &pos_answered_products_entry},
};

static const ev_emit changes_request_category_add_emits[] = {
    {.kind = POS_GROUP_DROPPED, .most = 1, .entry = &pos_group_dropped_entry},
    {.kind = POS_CATEGORY_CHANGE_SET, .most = 1, .entry = &pos_category_change_set_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
    {.kind = POS_ANSWERED_CATEGORIES, .most = 1, .entry = &pos_answered_categories_entry},
};

static const ev_emit changes_request_category_change_emits[] = {
    {.kind = POS_CATEGORY_CHANGE_SET, .most = 1, .entry = &pos_category_change_set_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
    {.kind = POS_ANSWERED_CATEGORIES, .most = 1, .entry = &pos_answered_categories_entry},
};

static const ev_emit changes_request_category_discard_emits[] = {
    {.kind = POS_CATEGORY_DROPPED, .most = 1, .entry = &pos_category_dropped_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
    {.kind = POS_ANSWERED_CATEGORIES, .most = 1, .entry = &pos_answered_categories_entry},
};

static const ev_emit changes_change_done_emits[] = {
    {.kind = POS_CHANGE_APPLIED, .most = 1, .entry = &pos_change_applied_entry},
    {.kind = POS_CHANGE_FAILED, .most = 1, .entry = &pos_change_failed_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_change_refused_emits[] = {
    {.kind = POS_CHANGE_FAILED, .most = 1, .entry = &pos_change_failed_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_category_done_emits[] = {
    {.kind = POS_CATEGORY_APPLIED, .most = 1, .entry = &pos_category_applied_entry},
    {.kind = POS_CATEGORY_FAILED, .most = 1, .entry = &pos_category_failed_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_category_refused_emits[] = {
    {.kind = POS_CATEGORY_FAILED, .most = 1, .entry = &pos_category_failed_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_put_category_emits[] = {
    {.kind = POS_CATEGORY_GONE, .most = CHANGES_GONE_PER_PUT, .entry = &pos_category_gone_entry},
    {.kind = POS_CATEGORY_SET, .most = 1, .entry = &pos_category_set_entry},
    {.kind = POS_CATEGORY_FAILED, .most = 1, .entry = &pos_category_failed_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_put_category_name_emits[] = {
    {.kind = POS_GROUP_DROPPED, .most = 1, .entry = &pos_group_dropped_entry},
    {.kind = POS_GROUP_SET, .most = 1, .entry = &pos_group_set_entry},
    {.kind = POS_CATEGORY_APPLIED, .most = 1, .entry = &pos_category_applied_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit changes_categories_complete_emits[] = {
    {.kind = POS_CATEGORY_GONE, .most = CHANGES_GONE_PER_PULL, .entry = &pos_category_gone_entry},
};

static const ev_handler changes_handlers[] = {
    {.kind = POS_REQUEST_ADD, .least = sizeof(pos_request_add),
     .entry = &pos_request_add_entry, .handle = changes_thunk_request_add,
     .emits = changes_request_add_emits,
     .emit_count = sizeof changes_request_add_emits / sizeof changes_request_add_emits[0]},
    {.kind = POS_REQUEST_CHANGE, .least = sizeof(pos_request_change),
     .entry = &pos_request_change_entry, .handle = changes_thunk_request_change,
     .emits = changes_request_change_emits,
     .emit_count = sizeof changes_request_change_emits / sizeof changes_request_change_emits[0]},
    {.kind = POS_REQUEST_CATEGORY_ADD, .least = sizeof(pos_request_category_add),
     .entry = &pos_request_category_add_entry, .handle = changes_thunk_request_category_add,
     .emits = changes_request_category_add_emits,
     .emit_count = sizeof changes_request_category_add_emits / sizeof changes_request_category_add_emits[0]},
    {.kind = POS_REQUEST_CATEGORY_CHANGE, .least = sizeof(pos_request_category_change),
     .entry = &pos_request_category_change_entry, .handle = changes_thunk_request_category_change,
     .emits = changes_request_category_change_emits,
     .emit_count = sizeof changes_request_category_change_emits / sizeof changes_request_category_change_emits[0]},
    {.kind = POS_REQUEST_CATEGORY_DISCARD, .least = sizeof(pos_request_category_discard),
     .entry = &pos_request_category_discard_entry, .handle = changes_thunk_request_category_discard,
     .emits = changes_request_category_discard_emits,
     .emit_count = sizeof changes_request_category_discard_emits / sizeof changes_request_category_discard_emits[0]},
    {.kind = POS_CHANGE_DONE, .least = sizeof(pos_change_done),
     .entry = &pos_change_done_entry, .handle = changes_thunk_change_done,
     .emits = changes_change_done_emits,
     .emit_count = sizeof changes_change_done_emits / sizeof changes_change_done_emits[0]},
    {.kind = POS_CHANGE_REFUSED, .least = sizeof(pos_failure),
     .entry = &pos_change_refused_entry, .handle = changes_thunk_change_refused,
     .emits = changes_change_refused_emits,
     .emit_count = sizeof changes_change_refused_emits / sizeof changes_change_refused_emits[0]},
    {.kind = POS_CATEGORY_DONE, .least = sizeof(pos_category_done),
     .entry = &pos_category_done_entry, .handle = changes_thunk_category_done,
     .emits = changes_category_done_emits,
     .emit_count = sizeof changes_category_done_emits / sizeof changes_category_done_emits[0]},
    {.kind = POS_CATEGORY_REFUSED, .least = sizeof(pos_failure),
     .entry = &pos_category_refused_entry, .handle = changes_thunk_category_refused,
     .emits = changes_category_refused_emits,
     .emit_count = sizeof changes_category_refused_emits / sizeof changes_category_refused_emits[0]},
    {.kind = POS_PUT_CATEGORY, .least = sizeof(pos_put_category),
     .entry = &pos_put_category_entry, .handle = changes_thunk_put_category,
     .emits = changes_put_category_emits,
     .emit_count = sizeof changes_put_category_emits / sizeof changes_put_category_emits[0]},
    {.kind = POS_PUT_CATEGORY_NAME, .least = sizeof(pos_group),
     .entry = &pos_put_category_name_entry, .handle = changes_thunk_put_category_name,
     .emits = changes_put_category_name_emits,
     .emit_count = sizeof changes_put_category_name_emits / sizeof changes_put_category_name_emits[0]},
    {.kind = POS_CATEGORIES_COMPLETE, .least = sizeof(pos_categories_complete),
     .entry = &pos_categories_complete_entry, .handle = changes_thunk_categories_complete,
     .emits = changes_categories_complete_emits,
     .emit_count = sizeof changes_categories_complete_emits / sizeof changes_categories_complete_emits[0]},
};

static const ev_read changes_reads[] = {
    {.selector = "pos.menu", .bytes = sizeof(items_menu)},
};

const ev_module changes_module = {
    .name = "pos.changes",
    .handlers = changes_handlers,
    .handler_count = sizeof changes_handlers / sizeof changes_handlers[0],
    .reads = changes_reads,
    .read_count = sizeof changes_reads / sizeof changes_reads[0],
    .state_bytes = 0,
};

const items_menu *changes_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(items_menu));
}

bool changes_emit_item_dropped(ev_out *out, const pos_key *event) {
    unsigned char *payload = ev_reserve(out, POS_ITEM_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_change_set(ev_out *out, const pos_change_set *event) {
    unsigned char *payload = ev_reserve(out, POS_CHANGE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_change_named(ev_out *out, const pos_change_named *event) {
    unsigned char *payload = ev_reserve(out, POS_CHANGE_NAMED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_rejected(ev_out *out, const pos_rejected *event) {
    unsigned char *payload = ev_reserve(out, POS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_group_dropped(ev_out *out, const pos_group_id *event) {
    unsigned char *payload = ev_reserve(out, POS_GROUP_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_change_set(ev_out *out, const pos_category_change_set *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_CHANGE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_dropped(ev_out *out, const pos_group_id *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_change_applied(ev_out *out, const pos_change_applied *event) {
    unsigned char *payload = ev_reserve(out, POS_CHANGE_APPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_change_failed(ev_out *out, const pos_failure *event) {
    unsigned char *payload = ev_reserve(out, POS_CHANGE_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_applied(ev_out *out, const pos_category_applied *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_APPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_failed(ev_out *out, const pos_failure *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_gone(ev_out *out, const pos_group_id *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_GONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_category_set(ev_out *out, const pos_category_set *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool changes_emit_group_set(ev_out *out, const pos_group *event) {
    unsigned char *payload = ev_reserve(out, POS_GROUP_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *changes_emit_answered_products(ev_out *out, const pos_answered_products *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_ANSWERED_PRODUCTS, CHANGES_PRODUCTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *changes_emit_answered_categories(ev_out *out, const pos_answered_categories *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, POS_ANSWERED_CATEGORIES, CHANGES_CATEGORIES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
