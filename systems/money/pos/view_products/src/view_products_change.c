#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static void view_products_put_no_change(rows *builder, uint8_t last) {
    rows_literal(builder, ": no change waiting");
    if (last == ITEMS_LAST_APPLIED) rows_literal(builder, "; the last change made here is on the POS");
    if (last == ITEMS_LAST_OUTSIDE) rows_literal(builder, "; the POS changed it itself since");
    rows_literal(builder, ".");
}

static bool view_products_waits_for_category(const items_change_info *change) {
    bool names_group = change->kind == POS_CHANGE_ADD || (change->mask & POS_FIELD_GROUP) != 0u;
    return change->state == POS_STATE_WAITING && names_group && items_group_is_local(change->group);
}

static void view_products_put_category_wait(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info category;
    bool failed = items_category_describe(menu, group, &category) && category.state == POS_STATE_FAILED;
    rows_literal(builder, failed ? ": change waiting; category " : ": change waiting until category ");
    view_products_put_category_id(builder, group);
    if (!failed) {
        rows_literal(builder, " is on the POS.");
        return;
    }
    rows_literal(builder, " was not added to the POS: ");
    view_products_put_reason(builder, category.reason);
}

static void view_products_put_state(rows *builder, const items_menu *menu, const items_change_info *change) {
    if (change->state == POS_STATE_FAILED) {
        rows_literal(builder, ": last change failed: ");
        view_products_put_reason(builder, change->reason);
        return;
    }
    if (view_products_waits_for_category(change)) {
        view_products_put_category_wait(builder, menu, change->group);
        return;
    }
    rows_literal(builder, ": change waiting.");
}

static void view_products_put_one_change(rows *builder, const view_products_subject *subject) {
    items_change_info change;
    items_view shown;
    uint32_t key = subject->answered->key;
    if (!items_item_view(subject->menu, key, &shown)) return;
    view_products_put_product_id(builder, shown.pos_id, shown.key);
    if (items_change_of(subject->menu, key, &change)) {
        view_products_put_state(builder, subject->menu, &change);
        rows_literal(builder, "\nRequested: ");
        view_products_put_requested(builder, subject->menu, &change);
        rows_literal(builder, ".");
    } else {
        view_products_put_no_change(builder, shown.last);
    }
    rows_literal(builder, "\n");
    view_products_put_product_line(builder, subject->menu, &shown);
}

static void view_products_put_change_line(rows *builder, const view_products_subject *subject, uint32_t item) {
    items_change_info change;
    if (!items_change_get(subject->menu, item, &change)) return;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_LINE);
    rows_literal(builder, "\n");
    view_products_put_product_id(builder, change.pos_id, change.key);
    if (change.state == POS_STATE_FAILED) {
        rows_literal(builder, " | failed: ");
        view_products_put_reason(builder, change.reason);
    } else {
        rows_literal(builder, " | waiting");
    }
    rows_literal(builder, " | ");
    view_products_put_requested(builder, subject->menu, &change);
}

static void view_products_put_waiting_and_failed(rows *builder, uint32_t waiting, uint32_t failed) {
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, waiting);
    rows_literal(builder, " waiting, ");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, failed);
    rows_literal(builder, " failed");
}

static void view_products_put_category_changes(rows *builder, const items_menu *menu) {
    uint32_t waiting = 0;
    uint32_t failed = 0;
    items_category_change_counts(menu, &waiting, &failed);
    if (waiting == 0u && failed == 0u) return;
    rows_literal(builder, "\nCategory changes: ");
    view_products_put_waiting_and_failed(builder, waiting, failed);
    rows_literal(builder, "; list_categories shows them.");
}

static void view_products_put_changes_head(rows *builder, const items_menu *menu, size_t count) {
    uint32_t waiting = 0;
    uint32_t failed = 0;
    items_category_change_counts(menu, &waiting, &failed);
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    if (count == 0u && waiting == 0u && failed == 0u) {
        rows_literal(builder, "0 changes: nothing is waiting for the POS.");
        return;
    }
    if (count == 0u) {
        rows_literal(builder, "0 changes: no product change is waiting for the POS.");
    } else {
        items_change_counts(menu, &waiting, &failed);
        words_put_count(builder, VIEW_PRODUCTS_KEY_NUMBER, count, &(words_noun){"change: ", "changes: "});
        view_products_put_waiting_and_failed(builder, waiting, failed);
        rows_literal(builder, ".");
    }
    view_products_put_category_changes(builder, menu);
}

static void view_products_put_all_changes(rows *builder, const view_products_subject *subject) {
    uint32_t *ids = subject->scratch->keys;
    size_t count = items_changes(subject->menu, ids, POS_CHANGES_CAP);
    view_products_run run = {.subject = subject, .put = view_products_put_change_line, .ids = ids,
                             .from = subject->answered->offset, .count = count};
    size_t stop;
    view_products_put_changes_head(builder, subject->menu, count);
    stop = view_products_put_lines(builder, &run);
    if (stop < count) view_products_put_more(builder, count - stop, stop, " shows the next ones.");
}

void view_products_fill_change(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    if (held->answered->key == 0u) {
        view_products_put_all_changes(builder, held);
        return;
    }
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    view_products_put_one_change(builder, held);
}
