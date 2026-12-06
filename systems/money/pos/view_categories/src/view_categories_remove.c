#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static void view_categories_put_back_office(rows *builder) {
    rows_literal(builder, "a person can delete it in the POS back office ("
                          "\320\241\321\202\320\276\320\272\320\270, "
                          "\320\220\321\200\321\202\320\270\320\272\321\203\320\273\320\275\320\270 \320\263\321\200\321\203\320\277\320\270).");
}

static void view_categories_put_info_row(rows *builder, const items_category_info *info) {
    rows_literal(builder, "\n");
    view_categories_put_category_line(builder, info);
}

static void view_categories_put_waiting_add(rows *builder, const items_category_info *info) {
    rows_literal(builder, "Refused: ");
    view_categories_put_label(builder, info);
    rows_literal(builder, " is still waiting to be added to the POS and cannot be withdrawn now; once it is on the POS, ");
    view_categories_put_back_office(builder);
    view_categories_put_info_row(builder, info);
}

static void view_categories_put_empty(rows *builder, const items_category_info *info) {
    rows_literal(builder, "Refused: the POS does not let this server delete categories; ");
    view_categories_put_label(builder, info);
    rows_literal(builder, " holds no products, so ");
    view_categories_put_back_office(builder);
    view_categories_put_info_row(builder, info);
}

static size_t view_categories_products_in(const view_categories_subject *subject, uint32_t group) {
    items_query query = {.group = group, .include_retired = true, .search = {NULL, 0}};
    uint32_t *keys = subject->scratch->keys;
    size_t count = items_list(subject->menu, &query, keys, POS_ITEMS_CAP);
    size_t kept = 0;
    items_view shown;
    for (size_t index = 0; index < count; index++) {
        if (items_item_view(subject->menu, keys[index], &shown) && shown.sale != ITEMS_SALE_GONE) keys[kept++] = keys[index];
    }
    return kept;
}

static void view_categories_put_holding_closing(rows *builder, size_t left, uint32_t group) {
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_LINE);
    rows_literal(builder, "\n");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, left);
    rows_literal(builder, " more not shown; list_products with category ");
    view_categories_put_category_id(builder, group);
    rows_literal(builder, " and include_retired shows them.");
}

static void view_categories_put_holding_head(rows *builder, const items_category_info *info) {
    uint64_t held = (uint64_t)info->on_sale + info->retired + info->deleted;
    rows_literal(builder, "Refused: the POS does not let this server delete categories; ");
    view_categories_put_label(builder, info);
    rows_literal(builder, " still holds ");
    words_put_count(builder, VIEW_CATEGORIES_KEY_NUMBER, held, &(words_noun){"product", "products"});
    rows_literal(builder, ". Move them to another category with update_product, then ");
    view_categories_put_back_office(builder);
    view_categories_put_info_row(builder, info);
}

static void view_categories_put_holding(rows *builder, const view_categories_subject *subject, const items_category_info *info) {
    size_t count;
    view_categories_run run = {.subject = subject, .put = view_categories_put_key_row, .ids = subject->scratch->keys, .from = 0};
    size_t stop;
    view_categories_put_holding_head(builder, info);
    count = view_categories_products_in(subject, info->group);
    run.count = count;
    stop = view_categories_put_lines(builder, &run);
    if (stop < count) view_categories_put_holding_closing(builder, count - stop, info->group);
}

void view_categories_fill_not_removable(rows *builder, const void *subject) {
    const view_categories_subject *held = subject;
    items_category_info info;
    uint8_t reason = held->answered->reason;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    if (!items_category_describe(held->menu, held->answered->group, &info)) return;
    if (reason == POS_REMOVE_GONE) {
        rows_literal(builder, "Refused: category ");
        view_categories_put_category_id(builder, info.group);
        rows_literal(builder, " is gone from the POS.");
    } else if (reason == POS_REMOVE_WAITING_ADD) {
        view_categories_put_waiting_add(builder, &info);
    } else if (reason == POS_REMOVE_EMPTY) {
        view_categories_put_empty(builder, &info);
    } else {
        view_categories_put_holding(builder, held, &info);
    }
}

static size_t view_categories_keys_waiting_for(const view_categories_subject *subject, uint32_t group) {
    uint32_t *keys = subject->scratch->keys;
    size_t count = items_changes(subject->menu, keys, POS_CHANGES_CAP);
    size_t kept = 0;
    items_change_info change;
    for (size_t index = 0; index < count; index++) {
        if (items_change_get(subject->menu, keys[index], &change) && change.group == group) keys[kept++] = change.key;
    }
    return kept;
}

static void view_categories_put_in_use_head(rows *builder, const view_categories_subject *subject, size_t count) {
    items_category_info info;
    uint32_t group = subject->answered->group;
    rows_literal(builder, "Refused: ");
    words_put_count(builder, VIEW_CATEGORIES_KEY_NUMBER, count, &(words_noun){"product waits", "products wait"});
    rows_literal(builder, " to go into ");
    if (items_category_describe(subject->menu, group, &info)) {
        view_categories_put_label(builder, &info);
    } else {
        rows_literal(builder, "category ");
        view_categories_put_category_id(builder, group);
    }
    rows_literal(builder, "; give them another category with update_product, or remove them with remove_product, first.");
}

static void view_categories_put_in_use(rows *builder, const view_categories_subject *subject) {
    size_t count = view_categories_keys_waiting_for(subject, subject->answered->group);
    view_categories_run run = {.subject = subject, .put = view_categories_put_key_row, .ids = subject->scratch->keys,
                               .from = 0, .count = count};
    size_t stop;
    view_categories_put_in_use_head(builder, subject, count);
    stop = view_categories_put_lines(builder, &run);
    if (stop < count) view_categories_put_more(builder, count - stop, " more not shown; get_product_change lists them.");
}

void view_categories_fill_refused(rows *builder, const void *subject) {
    const view_categories_subject *held = subject;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_HEAD);
    if (held->answered->reason == POS_REJECT_CATEGORY_IN_USE) {
        view_categories_put_in_use(builder, held);
        return;
    }
    rows_literal(builder, "Refused: ");
    view_categories_put_refusal(builder, held);
}
