#include "systems/club/pos/postool/src/postool_internal.h"

static const char not_read[] = " The POS menu has not been read yet.";

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_products_closing(core_buf_t *text, size_t left, size_t next) {
    core_buf_put_char(text, '\n');
    core_buf_put_u64(text, left);
    put_words(text, " more not shown; offset ");
    core_buf_put_u64(text, next);
    put_words(text, " shows the next ones, or narrow the list with category or search.");
}

size_t postool_put_key_lines(postool_call_t *call, const uint32_t *keys, size_t from, size_t count) {
    size_t index;
    for (index = from; index < count; index++) {
        size_t before = core_buf_len(call->text);
        core_buf_put_char(call->text, '\n');
        postool_put_key_line(call->text, call->catalog, keys[index]);
        if (!postool_line_fits(call, before, count - index - 1)) return index;
    }
    return count;
}

static void put_product_lines(postool_call_t *call, const uint32_t *keys, size_t count, size_t offset) {
    size_t stop = postool_put_key_lines(call, keys, offset, count);
    if (stop < count) put_products_closing(call->text, count - stop, stop);
}

static bool query_of(postool_call_t *call, const postool_args_t *args, pos_query_t *query) {
    query->group = 0;
    query->include_retired = args->include_retired;
    query->search = args->search;
    return !args->has_category || postool_find_category(call, args->category, &query->group);
}

void postool_list_products(postool_call_t *call, const postool_args_t *args) {
    pos_query_t query;
    size_t count;
    if (!query_of(call, args, &query)) return;
    count = pos_list(call->catalog, &query, call->keys, POS_ITEMS_CAP);
    postool_put_count(call->text, count, "product.", "products.");
    if (count == 0 && !pos_menu_read(call->catalog)) put_words(call->text, not_read);
    put_product_lines(call, call->keys, count, args->offset);
}

static size_t listed_categories(const pos_slice_t *catalog, uint32_t *groups) {
    size_t count = pos_group_list(catalog, groups, POS_GROUPS_CAP), index, kept = 0;
    pos_category_info_t info;
    for (index = 0; index < count; index++) {
        if (!pos_category(catalog, groups[index], &info) || (info.flags & POS_CATEGORY_FLAG_GONE) != 0) continue;
        groups[kept++] = groups[index];
    }
    return kept;
}

void postool_list_categories(postool_call_t *call, const postool_args_t *args) {
    size_t count = listed_categories(call->catalog, call->keys), index;
    (void)args;
    postool_put_count(call->text, count, "category.", "categories.");
    if (count == 0 && !pos_menu_read(call->catalog)) put_words(call->text, not_read);
    for (index = 0; index < count; index++) {
        core_buf_put_char(call->text, '\n');
        postool_put_group_line(call->text, call->catalog, call->keys[index]);
    }
}
