#include "systems/club/pos/postool/src/postool_internal.h"

static const postool_arg_t products_args[] = {
    {"category", postool_parse_category, false},
    {"search", postool_parse_search, false},
    {"include_retired", postool_parse_include_retired, false},
    {"offset", postool_parse_products_offset, false},
};

static const postool_arg_t add_args[] = {
    {"name", postool_parse_name, true},           {"category", postool_parse_category, true},
    {"price_eur", postool_parse_price_eur, false}, {"price_cents", postool_parse_price_cents, false},
    {"tax_group", postool_parse_tax_group, false}, {"unit", postool_parse_unit, false},
};

static const postool_arg_t update_args[] = {
    {"product_id", postool_parse_product_id, true}, {"name", postool_parse_name, false},
    {"category", postool_parse_category, false},     {"price_eur", postool_parse_price_eur, false},
    {"price_cents", postool_parse_price_cents, false},
};

static const postool_arg_t product_args[] = {{"product_id", postool_parse_product_id, true}};

static const postool_arg_t change_args[] = {
    {"product_id", postool_parse_product_id, false},
    {"offset", postool_parse_changes_offset, false},
};

static const postool_arg_t add_category_args[] = {
    {"name", postool_parse_name, true},
    {"order", postool_parse_order, false},
};

static const postool_arg_t update_category_args[] = {
    {"category", postool_parse_category, true},
    {"name", postool_parse_name, false},
    {"order", postool_parse_order, false},
};

static const postool_arg_t category_args[] = {{"category", postool_parse_category, true}};

static const postool_tool_t list_products_tool = {
    {products_args, sizeof products_args / sizeof products_args[0]}, postool_list_products};
static const postool_tool_t list_categories_tool = {{NULL, 0}, postool_list_categories};
static const postool_tool_t add_product_tool = {{add_args, sizeof add_args / sizeof add_args[0]}, postool_add_product};
static const postool_tool_t update_product_tool = {
    {update_args, sizeof update_args / sizeof update_args[0]}, postool_update_product};
static const postool_tool_t remove_product_tool = {
    {product_args, sizeof product_args / sizeof product_args[0]}, postool_remove_product};
static const postool_tool_t restore_product_tool = {
    {product_args, sizeof product_args / sizeof product_args[0]}, postool_restore_product};
static const postool_tool_t get_product_change_tool = {
    {change_args, sizeof change_args / sizeof change_args[0]}, postool_get_product_change};

static const postool_tool_t add_category_tool = {
    {add_category_args, sizeof add_category_args / sizeof add_category_args[0]}, postool_add_category};
static const postool_tool_t update_category_tool = {
    {update_category_args, sizeof update_category_args / sizeof update_category_args[0]}, postool_update_category};
static const postool_tool_t remove_category_tool = {
    {category_args, sizeof category_args / sizeof category_args[0]}, postool_remove_category};

bool postool_tool_list_products(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&list_products_tool, ctx, args, text, is_error);
}

bool postool_tool_list_categories(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&list_categories_tool, ctx, args, text, is_error);
}

bool postool_tool_add_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&add_product_tool, ctx, args, text, is_error);
}

bool postool_tool_update_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&update_product_tool, ctx, args, text, is_error);
}

bool postool_tool_remove_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&remove_product_tool, ctx, args, text, is_error);
}

bool postool_tool_restore_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&restore_product_tool, ctx, args, text, is_error);
}

bool postool_tool_get_product_change(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&get_product_change_tool, ctx, args, text, is_error);
}

bool postool_tool_add_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&add_category_tool, ctx, args, text, is_error);
}

bool postool_tool_update_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&update_category_tool, ctx, args, text, is_error);
}

bool postool_tool_remove_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return postool_run(&remove_category_tool, ctx, args, text, is_error);
}
