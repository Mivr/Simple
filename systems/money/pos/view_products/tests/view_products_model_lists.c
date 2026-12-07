#include <string.h>

#include "systems/money/pos/view_products/tests/view_products_model.h"

static void vm_more(vm_model *model, size_t left, size_t next, const char *tail) {
    vm_words(model, "\n");
    view_products_vm_number(model, left);
    vm_words(model, " more not shown; offset ");
    view_products_vm_number(model, next);
    vm_words(model, tail);
}

void vm_list(vm_model *model) {
    const pos_answered_products *answered = model->input.answered;
    core_str_t search = {(const char *)model->input.tail, model->input.tail_bytes};
    items_query query = {.group = answered->group, .include_retired = answered->include_retired != 0u, .search = search};
    size_t count = items_list(model->input.menu, &query, model->ids, POS_ITEMS_CAP);
    view_products_vm_number(model, count);
    vm_words(model, count == 1u ? " product." : " products.");
    if (count == 0u && !items_menu_read(model->input.menu)) vm_words(model, " The POS menu has not been read yet.");
    for (size_t index = answered->offset; index < count; index++) {
        size_t mark = model->used;
        vm_words(model, "\n");
        vm_key_line(model, model->ids[index]);
        if (view_products_vm_fits(model, count - index - 1u)) continue;
        model->used = mark;
        vm_more(model, count - index, index, " shows the next ones, or narrow the list with category or search.");
        return;
    }
}

static void vm_state(vm_model *model, const items_change_info *change) {
    items_category_info category;
    bool names_group = change->kind == POS_CHANGE_ADD || (change->mask & POS_FIELD_GROUP) != 0u;
    if (change->state == POS_STATE_FAILED) {
        vm_words(model, ": last change failed: ");
        vm_reason(model, change->reason);
    } else if (change->state == POS_STATE_WAITING && names_group && change->group >= 0x80000000u) {
        bool failed = items_category_describe(model->input.menu, change->group, &category) && category.state == POS_STATE_FAILED;
        vm_words(model, failed ? ": change waiting; category " : ": change waiting until category ");
        vm_category_id(model, change->group);
        vm_words(model, failed ? " was not added to the POS: " : " is on the POS.");
        if (failed) vm_reason(model, category.reason);
    } else {
        vm_words(model, ": change waiting.");
    }
}

static void vm_one(vm_model *model) {
    items_view shown;
    items_change_info change;
    uint32_t key = model->input.answered->key;
    if (!items_item_view(model->input.menu, key, &shown)) return;
    vm_product_id(model, shown.pos_id, shown.key);
    if (items_change_of(model->input.menu, key, &change)) {
        vm_state(model, &change);
        vm_words(model, "\nRequested: ");
        vm_requested(model, &change);
        vm_words(model, ".");
    } else {
        vm_words(model, ": no change waiting");
        if (shown.last == ITEMS_LAST_APPLIED) vm_words(model, "; the last change made here is on the POS");
        if (shown.last == ITEMS_LAST_OUTSIDE) vm_words(model, "; the POS changed it itself since");
        vm_words(model, ".");
    }
    vm_words(model, "\n");
    vm_product_line(model, &shown);
}

static void vm_counts(vm_model *model, uint32_t waiting, uint32_t failed) {
    view_products_vm_number(model, waiting);
    vm_words(model, " waiting, ");
    view_products_vm_number(model, failed);
    vm_words(model, " failed");
}

static void vm_head(vm_model *model, size_t count) {
    uint32_t waiting = 0;
    uint32_t failed = 0;
    items_category_change_counts(model->input.menu, &waiting, &failed);
    if (count == 0u && waiting == 0u && failed == 0u) {
        vm_words(model, "0 changes: nothing is waiting for the POS.");
        return;
    }
    if (count == 0u) {
        vm_words(model, "0 changes: no product change is waiting for the POS.");
    } else {
        uint32_t product_waiting = 0;
        uint32_t product_failed = 0;
        items_change_counts(model->input.menu, &product_waiting, &product_failed);
        view_products_vm_number(model, count);
        vm_words(model, count == 1u ? " change: " : " changes: ");
        vm_counts(model, product_waiting, product_failed);
        vm_words(model, ".");
    }
    if (waiting == 0u && failed == 0u) return;
    vm_words(model, "\nCategory changes: ");
    vm_counts(model, waiting, failed);
    vm_words(model, "; list_categories shows them.");
}

static void vm_change_line(vm_model *model, uint32_t item) {
    items_change_info change;
    if (!items_change_get(model->input.menu, item, &change)) return;
    vm_words(model, "\n");
    vm_product_id(model, change.pos_id, change.key);
    if (change.state == POS_STATE_FAILED) {
        vm_words(model, " | failed: ");
        vm_reason(model, change.reason);
    } else {
        vm_words(model, " | waiting");
    }
    vm_words(model, " | ");
    vm_requested(model, &change);
}

static void vm_all(vm_model *model) {
    size_t count = items_changes(model->input.menu, model->ids, POS_CHANGES_CAP);
    vm_head(model, count);
    for (size_t index = model->input.answered->offset; index < count; index++) {
        size_t mark = model->used;
        vm_change_line(model, model->ids[index]);
        if (view_products_vm_fits(model, count - index - 1u)) continue;
        model->used = mark;
        vm_more(model, count - index, index, " shows the next ones.");
        return;
    }
}

void vm_change(vm_model *model) {
    if (model->input.answered->key == 0u) {
        vm_all(model);
        return;
    }
    vm_one(model);
}
