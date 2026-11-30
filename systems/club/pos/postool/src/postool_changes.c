#include "systems/club/pos/postool/src/postool_internal.h"

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_no_change(core_buf_t *text, uint8_t last) {
    put_words(text, ": no change waiting");
    if (last == POS_LAST_APPLIED) put_words(text, "; the last change made here is on the POS");
    if (last == POS_LAST_OUTSIDE) put_words(text, "; the POS changed it itself since");
    core_buf_put_char(text, '.');
}

static bool waits_for_category(const pos_change_info_t *change) {
    bool names_group = change->kind == POS_CHANGE_ADD || (change->mask & POS_FIELD_GROUP) != 0;
    return change->state == POS_STATE_WAITING && names_group && pos_group_is_local(change->group);
}

static void put_category_wait(core_buf_t *text, const pos_slice_t *catalog, uint32_t group) {
    pos_category_info_t category;
    bool failed = pos_category(catalog, group, &category) && category.state == POS_STATE_FAILED;
    put_words(text, failed ? ": change waiting; category " : ": change waiting until category ");
    postool_put_category_id(text, group);
    if (!failed) {
        put_words(text, " is on the POS.");
        return;
    }
    put_words(text, " was not added to the POS: ");
    postool_put_reason(text, category.reason);
}

static void put_state(core_buf_t *text, const pos_slice_t *catalog, const pos_change_info_t *change) {
    if (change->state == POS_STATE_FAILED) {
        put_words(text, ": last change failed: ");
        postool_put_reason(text, change->reason);
        return;
    }
    if (waits_for_category(change)) {
        put_category_wait(text, catalog, change->group);
        return;
    }
    put_words(text, ": change waiting.");
}

static void product_change(postool_call_t *call, const postool_args_t *args) {
    pos_change_info_t change;
    pos_view_t view;
    uint32_t key;
    if (!postool_find_product(call, args, &key) || !pos_view(call->catalog, key, &view)) return;
    postool_put_product_id(call->text, view.pos_id, view.key);
    if (pos_change_of(call->catalog, key, &change)) {
        put_state(call->text, call->catalog, &change);
        put_words(call->text, "\nRequested: ");
        postool_put_requested(call->text, call->catalog, &change);
        core_buf_put_char(call->text, '.');
    } else {
        put_no_change(call->text, view.last);
    }
    core_buf_put_char(call->text, '\n');
    postool_put_product_line(call->text, call->catalog, &view);
}

static void put_change_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t id) {
    pos_change_info_t change;
    if (!pos_change_get(catalog, id, &change)) return;
    core_buf_put_char(text, '\n');
    postool_put_product_id(text, change.pos_id, change.key);
    if (change.state == POS_STATE_FAILED) {
        put_words(text, " | failed: ");
        postool_put_reason(text, change.reason);
    } else {
        put_words(text, " | waiting");
    }
    put_words(text, " | ");
    postool_put_requested(text, catalog, &change);
}

static void put_waiting_and_failed(core_buf_t *text, uint32_t waiting, uint32_t failed) {
    core_buf_put_u64(text, waiting);
    put_words(text, " waiting, ");
    core_buf_put_u64(text, failed);
    put_words(text, " failed");
}

static void put_category_changes(const pos_slice_t *catalog, core_buf_t *text) {
    uint32_t waiting = 0, failed = 0;
    pos_category_change_counts(catalog, &waiting, &failed);
    if (waiting == 0 && failed == 0) return;
    put_words(text, "\nCategory changes: ");
    put_waiting_and_failed(text, waiting, failed);
    put_words(text, "; list_categories shows them.");
}

static void put_changes_head(const pos_slice_t *catalog, core_buf_t *text, size_t count) {
    uint32_t waiting = 0, failed = 0;
    pos_category_change_counts(catalog, &waiting, &failed);
    if (count == 0 && waiting == 0 && failed == 0) {
        put_words(text, "0 changes: nothing is waiting for the POS.");
        return;
    }
    if (count == 0) {
        put_words(text, "0 changes: no product change is waiting for the POS.");
    } else {
        pos_change_counts(catalog, &waiting, &failed);
        postool_put_count(text, count, "change: ", "changes: ");
        put_waiting_and_failed(text, waiting, failed);
        core_buf_put_char(text, '.');
    }
    put_category_changes(catalog, text);
}

static void put_changes_closing(core_buf_t *text, size_t left, size_t next) {
    core_buf_put_char(text, '\n');
    core_buf_put_u64(text, left);
    put_words(text, " more not shown; offset ");
    core_buf_put_u64(text, next);
    put_words(text, " shows the next ones.");
}

static void all_changes(postool_call_t *call, const postool_args_t *args) {
    const uint32_t *ids = call->keys;
    size_t count = pos_changes(call->catalog, call->keys, POS_CHANGES_CAP), index;
    put_changes_head(call->catalog, call->text, count);
    for (index = args->offset; index < count; index++) {
        size_t before = core_buf_len(call->text);
        put_change_line(call->text, call->catalog, ids[index]);
        if (!postool_line_fits(call, before, count - index - 1)) {
            put_changes_closing(call->text, count - index, index);
            return;
        }
    }
}

void postool_get_product_change(postool_call_t *call, const postool_args_t *args) {
    if (args->has_product) {
        product_change(call, args);
        return;
    }
    all_changes(call, args);
}
