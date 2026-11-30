#ifndef POSTOOL_SRC_INTERNAL_H
#define POSTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/pos/postool/postool.h"

enum { POSTOOL_CLOSING_RESERVE = 128, POSTOOL_LINE_MAX = 512, POSTOOL_GROUP_LINE_MAX = 368 };

_Static_assert(POS_GROUPS_CAP * POSTOOL_GROUP_LINE_MAX + POSTOOL_CLOSING_RESERVE <= POSTOOL_TEXT_BUDGET,
               "list_categories always fits the text budget");

typedef struct {
    bool has_product;
    bool product_is_key;
    uint32_t product_number;
    bool has_name;
    core_str_t name;
    bool has_category;
    core_str_t category;
    bool has_eur;
    bool has_cents;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    bool include_retired;
    core_str_t search;
    uint32_t offset;
    bool has_order;
    uint16_t order;
} postool_args_t;

typedef struct {
    const pos_slice_t *catalog;
    const club_env_t *env;
    uint32_t *keys;
    ev_t *facts;
    core_buf_t *text;
    bool *is_error;
    size_t start;
} postool_call_t;

typedef bool (*postool_parse_fn)(const json_value_t *value, postool_args_t *args, core_buf_t *text);

typedef struct {
    const char *name;
    postool_parse_fn parse;
    bool required;
} postool_arg_t;

typedef struct {
    const postool_arg_t *args;
    size_t n_args;
} postool_spec_t;

typedef void (*postool_run_fn)(postool_call_t *call, const postool_args_t *args);

typedef struct {
    postool_spec_t spec;
    postool_run_fn run;
} postool_tool_t;

typedef struct {
    uint32_t key;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
} postool_subject_t;

bool postool_run(const postool_tool_t *tool, void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
void postool_fail(postool_call_t *call, const char *message);
size_t postool_written(const postool_call_t *call);

bool postool_parse(const postool_spec_t *spec, const json_value_t *args, postool_args_t *out, core_buf_t *text);
bool postool_parse_product_id(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_name(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_category(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_search(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_include_retired(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_products_offset(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_changes_offset(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_tax_group(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_unit(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_price_eur(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_price_cents(const json_value_t *value, postool_args_t *args, core_buf_t *text);
bool postool_parse_order(const json_value_t *value, postool_args_t *args, core_buf_t *text);

bool postool_digits(core_str_t digits, uint32_t *number);
bool postool_find_product(postool_call_t *call, const postool_args_t *args, uint32_t *key);
bool postool_find_category(postool_call_t *call, core_str_t category, uint32_t *group);
bool postool_one_price(postool_call_t *call, const postool_args_t *args);

void postool_put_text(core_buf_t *text, core_str_t value);
void postool_put_amount(core_buf_t *text, int32_t price_cents);
void postool_put_price(core_buf_t *text, int32_t price_cents);
void postool_put_product_id(core_buf_t *text, uint32_t pos_id, uint32_t key);
void postool_put_group(core_buf_t *text, const pos_slice_t *catalog, uint32_t group);
void postool_put_category(core_buf_t *text, const pos_slice_t *catalog, const pos_view_t *view);
void postool_put_reason(core_buf_t *text, core_str_t reason);
void postool_put_product_line(core_buf_t *text, const pos_slice_t *catalog, const pos_view_t *view);
void postool_put_key_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t key);
void postool_put_requested(core_buf_t *text, const pos_slice_t *catalog, const pos_change_info_t *change);
void postool_put_count(core_buf_t *text, size_t count, const char *one, const char *many);
void postool_put_category_id(core_buf_t *text, uint32_t group);
void postool_put_category_label(core_buf_t *text, const pos_category_info_t *info);
void postool_put_category_line(core_buf_t *text, const pos_category_info_t *info);
void postool_put_group_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t group);

bool postool_line_fits(postool_call_t *call, size_t before, size_t left_after);
size_t postool_put_key_lines(postool_call_t *call, const uint32_t *keys, size_t from, size_t count);

bool postool_submit(postool_call_t *call, uint16_t type, const void *payload, size_t bytes, size_t *count);

void postool_request(postool_call_t *call, uint16_t type, const void *payload, size_t bytes,
                     const postool_subject_t *subject);
void postool_refuse(postool_call_t *call, const pos_rejected_t *rejected, const postool_subject_t *subject);
void postool_category_request(postool_call_t *call, uint16_t type, const void *payload, size_t bytes, uint32_t group);
void postool_refuse_category(postool_call_t *call, const pos_rejected_t *rejected, uint32_t group);
void postool_refuse_in_use(postool_call_t *call, uint32_t group);

void postool_list_products(postool_call_t *call, const postool_args_t *args);
void postool_list_categories(postool_call_t *call, const postool_args_t *args);
void postool_add_product(postool_call_t *call, const postool_args_t *args);
void postool_update_product(postool_call_t *call, const postool_args_t *args);
void postool_remove_product(postool_call_t *call, const postool_args_t *args);
void postool_restore_product(postool_call_t *call, const postool_args_t *args);
void postool_get_product_change(postool_call_t *call, const postool_args_t *args);
void postool_add_category(postool_call_t *call, const postool_args_t *args);
void postool_update_category(postool_call_t *call, const postool_args_t *args);
void postool_remove_category(postool_call_t *call, const postool_args_t *args);

bool postool_tool_list_products(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_list_categories(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_add_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_update_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_remove_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_restore_product(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_get_product_change(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_add_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_update_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool postool_tool_remove_category(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
