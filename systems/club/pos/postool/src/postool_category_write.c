#include <string.h>

#include "systems/club/pos/postool/src/postool_internal.h"

static const char back_office[] = "a person can delete it in the POS back office (Стоки, Артикулни групи).";

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void copy_name(char name[POS_NAME_BYTES], core_str_t value) {
    memset(name, 0, POS_NAME_BYTES);
    memcpy(name, value.ptr, value.len < POS_NAME_BYTES ? value.len : POS_NAME_BYTES);
}

void postool_add_category(postool_call_t *call, const postool_args_t *args) {
    pos_request_category_add_t add;
    memset(&add, 0, sizeof add);
    add.mask = POS_CATEGORY_FIELD_NAME;
    copy_name(add.name, args->name);
    if (args->has_order) {
        add.mask |= POS_CATEGORY_FIELD_ORDER;
        add.order = args->order;
    }
    postool_category_request(call, POS_REQUEST_CATEGORY_ADD, &add, sizeof add, 0);
}

void postool_update_category(postool_call_t *call, const postool_args_t *args) {
    pos_request_category_change_t change;
    memset(&change, 0, sizeof change);
    if (!args->has_name && !args->has_order) {
        postool_fail(call, "give at least one of name and order");
        return;
    }
    if (!postool_find_category(call, args->category, &change.group)) return;
    if (args->has_name) {
        change.mask |= POS_CATEGORY_FIELD_NAME;
        copy_name(change.name, args->name);
    }
    if (args->has_order) {
        change.mask |= POS_CATEGORY_FIELD_ORDER;
        change.order = args->order;
    }
    postool_category_request(call, POS_REQUEST_CATEGORY_CHANGE, &change, sizeof change, change.group);
}

static void refuse_with_line(postool_call_t *call, const pos_category_info_t *info) {
    core_buf_put_char(call->text, '\n');
    postool_put_category_line(call->text, info);
}

static void refuse_gone(postool_call_t *call, const pos_category_info_t *info) {
    *call->is_error = true;
    put_words(call->text, "Refused: category ");
    postool_put_category_id(call->text, info->group);
    put_words(call->text, " is gone from the POS.");
}

static void refuse_waiting_add(postool_call_t *call, const pos_category_info_t *info) {
    *call->is_error = true;
    put_words(call->text, "Refused: ");
    postool_put_category_label(call->text, info);
    put_words(call->text, " is still waiting to be added to the POS and cannot be withdrawn now; once it is on the "
                          "POS, ");
    put_words(call->text, back_office);
    refuse_with_line(call, info);
}

static void refuse_empty(postool_call_t *call, const pos_category_info_t *info) {
    *call->is_error = true;
    put_words(call->text, "Refused: the POS does not let this server delete categories; ");
    postool_put_category_label(call->text, info);
    put_words(call->text, " holds no products, so ");
    put_words(call->text, back_office);
    refuse_with_line(call, info);
}

static size_t products_in(postool_call_t *call, uint32_t group) {
    pos_query_t query = {group, true, {NULL, 0}};
    size_t count = pos_list(call->catalog, &query, call->keys, POS_ITEMS_CAP), index, kept = 0;
    pos_view_t view;
    for (index = 0; index < count; index++) {
        if (pos_view(call->catalog, call->keys[index], &view) && view.sale != POS_SALE_GONE) {
            call->keys[kept++] = call->keys[index];
        }
    }
    return kept;
}

static void put_products_closing(core_buf_t *text, size_t left, uint32_t group) {
    core_buf_put_char(text, '\n');
    core_buf_put_u64(text, left);
    put_words(text, " more not shown; list_products with category ");
    postool_put_category_id(text, group);
    put_words(text, " and include_retired shows them.");
}

static void refuse_holding(postool_call_t *call, const pos_category_info_t *info) {
    size_t held = info->on_sale + info->retired + info->deleted, count, stop;
    *call->is_error = true;
    put_words(call->text, "Refused: the POS does not let this server delete categories; ");
    postool_put_category_label(call->text, info);
    put_words(call->text, " still holds ");
    postool_put_count(call->text, held, "product", "products");
    put_words(call->text, ". Move them to another category with update_product, then ");
    put_words(call->text, back_office);
    refuse_with_line(call, info);
    count = products_in(call, info->group);
    stop = postool_put_key_lines(call, call->keys, 0, count);
    if (stop < count) put_products_closing(call->text, count - stop, info->group);
}

static void discard(postool_call_t *call, uint32_t group) {
    pos_group_id_t discarded;
    memset(&discarded, 0, sizeof discarded);
    discarded.group = group;
    postool_category_request(call, POS_REQUEST_CATEGORY_DISCARD, &discarded, sizeof discarded, group);
}

static bool failed_add(const pos_category_info_t *info) {
    return info->change != 0 && info->kind == POS_CHANGE_ADD && info->state == POS_STATE_FAILED;
}

void postool_remove_category(postool_call_t *call, const postool_args_t *args) {
    pos_category_info_t info;
    uint32_t group;
    if (!postool_find_category(call, args->category, &group)) return;
    if (!pos_category(call->catalog, group, &info)) {
        postool_fail(call, "unknown category; list_categories shows them");
    } else if ((info.flags & POS_CATEGORY_FLAG_GONE) != 0) {
        refuse_gone(call, &info);
    } else if ((info.flags & POS_CATEGORY_FLAG_LOCAL) != 0 && failed_add(&info)) {
        discard(call, group);
    } else if ((info.flags & POS_CATEGORY_FLAG_LOCAL) != 0) {
        refuse_waiting_add(call, &info);
    } else if (info.empty) {
        refuse_empty(call, &info);
    } else {
        refuse_holding(call, &info);
    }
}
