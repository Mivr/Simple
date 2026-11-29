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

static void put_product_lines(postool_call_t *call, const uint32_t *keys, size_t count, size_t offset) {
    size_t index;
    for (index = offset; index < count; index++) {
        size_t before = core_buf_len(call->text);
        core_buf_put_char(call->text, '\n');
        postool_put_key_line(call->text, call->catalog, keys[index]);
        if (!postool_line_fits(call, before, count - index - 1)) {
            put_products_closing(call->text, count - index, index);
            return;
        }
    }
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

static void put_defaults(core_buf_t *text, const pos_group_info_t *info) {
    if (info->tax_group == 0 && info->unit == 0) {
        put_words(text, " | no defaults");
        return;
    }
    put_words(text, " | defaults: tax group ");
    core_buf_put_u64(text, info->tax_group);
    put_words(text, ", unit ");
    core_buf_put_u64(text, info->unit);
}

static void put_group_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t group) {
    pos_group_info_t info;
    if (!pos_group_info(catalog, group, &info)) return;
    core_buf_put_char(text, '\n');
    core_buf_put_u64(text, info.group);
    put_words(text, " | ");
    if (info.name.len == 0) put_words(text, "(no name)");
    postool_put_text(text, info.name);
    put_words(text, " | ");
    core_buf_put_u64(text, info.on_sale);
    put_words(text, " on sale, ");
    core_buf_put_u64(text, info.retired);
    put_words(text, " retired");
    put_defaults(text, &info);
    if ((info.flags & POS_FLAG_NAME_CUT) != 0) put_words(text, " | name shortened");
}

void postool_list_categories(postool_call_t *call, const postool_args_t *args) {
    uint32_t groups[POS_GROUPS_CAP];
    size_t count = pos_group_list(call->catalog, groups, POS_GROUPS_CAP), index;
    (void)args;
    postool_put_count(call->text, count, "category.", "categories.");
    if (count == 0 && !pos_menu_read(call->catalog)) put_words(call->text, not_read);
    for (index = 0; index < count; index++) put_group_line(call->text, call->catalog, groups[index]);
}
