#include <stddef.h>
#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static void items_thunk_put_item(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_put_item event;
    memcpy(&event, payload, sizeof event);
    items_on_put_item(view, head, &event, out);
}

static void items_thunk_put_item_name(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_put_name event;
    memcpy(&event, payload, sizeof event);
    items_on_put_item_name(view, head, &event, out);
}

static void items_thunk_put_group(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    items_on_put_group(view, head, &event, out);
}

static void items_thunk_pull_complete(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pos_pull_complete event;
    memcpy(&event, payload, sizeof event);
    items_on_pull_complete(view, head, &event, out);
}

static void items_menu_thunk_item_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_item_set event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_item_set(state, head, &event);
}

static void items_menu_thunk_item_named(void *state, const ev_head *head, const unsigned char *payload) {
    pos_item_named event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_item_named(state, head, &event);
}

static void items_menu_thunk_item_gone(void *state, const ev_head *head, const unsigned char *payload) {
    pos_key event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_item_gone(state, head, &event);
}

static void items_menu_thunk_item_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_key event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_item_dropped(state, head, &event);
}

static void items_menu_thunk_group_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_group_set(state, head, &event);
}

static void items_menu_thunk_group_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_group_dropped(state, head, &event);
}

static void items_menu_thunk_change_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_set event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_change_set(state, head, &event);
}

static void items_menu_thunk_change_named(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_named event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_change_named(state, head, &event);
}

static void items_menu_thunk_change_applied(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_applied event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_change_applied(state, head, &event);
}

static void items_menu_thunk_change_failed(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_change_failed(state, head, &event);
}

static void items_menu_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    pos_rejected event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_rejected(state, head, &event);
}

static void items_menu_thunk_category_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_set event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_set(state, head, &event);
}

static void items_menu_thunk_category_gone(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_gone(state, head, &event);
}

static void items_menu_thunk_category_change_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_change_set event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_change_set(state, head, &event);
}

static void items_menu_thunk_category_applied(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_applied event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_applied(state, head, &event);
}

static void items_menu_thunk_category_failed(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_failed(state, head, &event);
}

static void items_menu_thunk_category_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    items_menu_on_category_dropped(state, head, &event);
}

static const ev_emit items_put_item_emits[] = {
    {.kind = POS_ITEM_GONE, .most = ITEMS_GONE_PER_PUT, .entry = &pos_item_gone_entry},
    {.kind = POS_ITEM_DROPPED, .most = 1, .entry = &pos_item_dropped_entry},
    {.kind = POS_ITEM_SET, .most = 1, .entry = &pos_item_set_entry},
    {.kind = POS_CHANGE_APPLIED, .most = 1, .entry = &pos_change_applied_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit items_put_item_name_emits[] = {
    {.kind = POS_ITEM_NAMED, .most = 1, .entry = &pos_item_named_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit items_put_group_emits[] = {
    {.kind = POS_GROUP_DROPPED, .most = 1, .entry = &pos_group_dropped_entry},
    {.kind = POS_GROUP_SET, .most = 1, .entry = &pos_group_set_entry},
    {.kind = POS_CATEGORY_APPLIED, .most = 1, .entry = &pos_category_applied_entry},
    {.kind = POS_REJECTED, .most = 1, .entry = &pos_rejected_entry},
};

static const ev_emit items_pull_complete_emits[] = {
    {.kind = POS_ITEM_GONE, .most = ITEMS_GONE_PER_PULL, .entry = &pos_item_gone_entry},
};

static const ev_handler items_handlers[] = {
    {.kind = POS_PUT_ITEM, .least = sizeof(pos_put_item), .entry = &pos_put_item_entry, .handle = items_thunk_put_item,
     .emits = items_put_item_emits, .emit_count = sizeof items_put_item_emits / sizeof items_put_item_emits[0]},
    {.kind = POS_PUT_ITEM_NAME, .least = sizeof(pos_put_name), .entry = &pos_put_item_name_entry, .handle = items_thunk_put_item_name,
     .emits = items_put_item_name_emits, .emit_count = sizeof items_put_item_name_emits / sizeof items_put_item_name_emits[0]},
    {.kind = POS_PUT_GROUP, .least = sizeof(pos_group), .entry = &pos_put_group_entry, .handle = items_thunk_put_group,
     .emits = items_put_group_emits, .emit_count = sizeof items_put_group_emits / sizeof items_put_group_emits[0]},
    {.kind = POS_PULL_COMPLETE, .least = sizeof(pos_pull_complete), .entry = &pos_pull_complete_entry, .handle = items_thunk_pull_complete,
     .emits = items_pull_complete_emits, .emit_count = sizeof items_pull_complete_emits / sizeof items_pull_complete_emits[0]},
};

static const ev_fold items_menu_folds[] = {
    {.kind = POS_ITEM_SET, .least = sizeof(pos_item_set), .entry = &pos_item_set_entry, .fold = items_menu_thunk_item_set},
    {.kind = POS_ITEM_NAMED, .least = sizeof(pos_item_named), .entry = &pos_item_named_entry, .fold = items_menu_thunk_item_named},
    {.kind = POS_ITEM_GONE, .least = sizeof(pos_key), .entry = &pos_item_gone_entry, .fold = items_menu_thunk_item_gone},
    {.kind = POS_ITEM_DROPPED, .least = sizeof(pos_key), .entry = &pos_item_dropped_entry, .fold = items_menu_thunk_item_dropped},
    {.kind = POS_GROUP_SET, .least = sizeof(pos_group), .entry = &pos_group_set_entry, .fold = items_menu_thunk_group_set},
    {.kind = POS_GROUP_DROPPED, .least = sizeof(pos_group_id), .entry = &pos_group_dropped_entry, .fold = items_menu_thunk_group_dropped},
    {.kind = POS_CHANGE_SET, .least = sizeof(pos_change_set), .entry = &pos_change_set_entry, .fold = items_menu_thunk_change_set},
    {.kind = POS_CHANGE_NAMED, .least = sizeof(pos_change_named), .entry = &pos_change_named_entry, .fold = items_menu_thunk_change_named},
    {.kind = POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied), .entry = &pos_change_applied_entry, .fold = items_menu_thunk_change_applied},
    {.kind = POS_CHANGE_FAILED, .least = sizeof(pos_failure), .entry = &pos_change_failed_entry, .fold = items_menu_thunk_change_failed},
    {.kind = POS_REJECTED, .least = sizeof(pos_rejected), .entry = &pos_rejected_entry, .fold = items_menu_thunk_rejected},
    {.kind = POS_CATEGORY_SET, .least = sizeof(pos_category_set), .entry = &pos_category_set_entry, .fold = items_menu_thunk_category_set},
    {.kind = POS_CATEGORY_GONE, .least = sizeof(pos_group_id), .entry = &pos_category_gone_entry, .fold = items_menu_thunk_category_gone},
    {.kind = POS_CATEGORY_CHANGE_SET, .least = sizeof(pos_category_change_set), .entry = &pos_category_change_set_entry,
     .fold = items_menu_thunk_category_change_set},
    {.kind = POS_CATEGORY_APPLIED, .least = sizeof(pos_category_applied), .entry = &pos_category_applied_entry, .fold = items_menu_thunk_category_applied},
    {.kind = POS_CATEGORY_FAILED, .least = sizeof(pos_failure), .entry = &pos_category_failed_entry, .fold = items_menu_thunk_category_failed},
    {.kind = POS_CATEGORY_DROPPED, .least = sizeof(pos_group_id), .entry = &pos_category_dropped_entry, .fold = items_menu_thunk_category_dropped},
};

static const ev_selector items_selectors[] = {
    {.name = "pos.menu", .offset = offsetof(items_state, menu), .bytes = sizeof(items_menu),
     .folds = items_menu_folds, .fold_count = sizeof items_menu_folds / sizeof items_menu_folds[0]},
};

static const ev_read items_reads[] = {
    {.selector = "pos.menu", .bytes = sizeof(items_menu)},
};

const ev_module items_module = {
    .name = "pos.items",
    .handlers = items_handlers,
    .handler_count = sizeof items_handlers / sizeof items_handlers[0],
    .reads = items_reads,
    .read_count = sizeof items_reads / sizeof items_reads[0],
    .selectors = items_selectors,
    .selector_count = sizeof items_selectors / sizeof items_selectors[0],
    .state_bytes = sizeof(items_state),
};

const items_menu *items_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(items_menu));
}

bool items_emit_item_set(ev_out *out, const pos_item_set *event) {
    unsigned char *payload = ev_reserve(out, POS_ITEM_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_item_named(ev_out *out, const pos_item_named *event) {
    unsigned char *payload = ev_reserve(out, POS_ITEM_NAMED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_item_gone(ev_out *out, const pos_key *event) {
    unsigned char *payload = ev_reserve(out, POS_ITEM_GONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_item_dropped(ev_out *out, const pos_key *event) {
    unsigned char *payload = ev_reserve(out, POS_ITEM_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_group_set(ev_out *out, const pos_group *event) {
    unsigned char *payload = ev_reserve(out, POS_GROUP_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_group_dropped(ev_out *out, const pos_group_id *event) {
    unsigned char *payload = ev_reserve(out, POS_GROUP_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_change_applied(ev_out *out, const pos_change_applied *event) {
    unsigned char *payload = ev_reserve(out, POS_CHANGE_APPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_category_applied(ev_out *out, const pos_category_applied *event) {
    unsigned char *payload = ev_reserve(out, POS_CATEGORY_APPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool items_emit_rejected(ev_out *out, const pos_rejected *event) {
    unsigned char *payload = ev_reserve(out, POS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
