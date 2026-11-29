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

static void put_state(core_buf_t *text, const pos_change_info_t *change) {
    if (change->state == POS_STATE_FAILED) {
        put_words(text, ": last change failed: ");
        postool_put_reason(text, change->reason);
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
        put_state(call->text, &change);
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

static void put_changes_head(const pos_slice_t *catalog, core_buf_t *text, size_t count) {
    uint32_t waiting = 0, failed = 0;
    if (count == 0) {
        put_words(text, "0 changes: nothing is waiting for the POS.");
        return;
    }
    pos_change_counts(catalog, &waiting, &failed);
    postool_put_count(text, count, "change: ", "changes: ");
    core_buf_put_u64(text, waiting);
    put_words(text, " waiting, ");
    core_buf_put_u64(text, failed);
    put_words(text, " failed.");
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
