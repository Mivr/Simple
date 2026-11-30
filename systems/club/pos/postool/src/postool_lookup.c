#include "systems/club/pos/postool/src/postool_internal.h"

bool postool_find_product(postool_call_t *call, const postool_args_t *args, uint32_t *key) {
    pos_view_t view;
    uint32_t found = args->product_number;
    if (!args->product_is_key) found = pos_key_of_pos_id(call->catalog, args->product_number);
    if (found != 0 && pos_view(call->catalog, found, &view)) {
        *key = found;
        return true;
    }
    postool_fail(call, "unknown product_id; list_products shows the ids");
    return false;
}

static uint32_t category_of_key(const pos_slice_t *catalog, core_str_t category) {
    core_str_t prefix = core_str_from_cstr("new-");
    uint32_t key = 0;
    if (!core_str_starts_with(category, prefix)) return 0;
    category.ptr += prefix.len;
    category.len -= prefix.len;
    if (category.len > 1 && category.ptr[0] == '0') return 0;
    if (!postool_digits(category, &key)) return 0;
    return pos_category_of_key(catalog, key);
}

static uint32_t category_of_id(const pos_slice_t *catalog, core_str_t category) {
    pos_group_info_t info;
    uint32_t number = 0;
    if (!postool_digits(category, &number) || pos_group_is_local(number)) return 0;
    return pos_group_info(catalog, number, &info) ? number : 0;
}

bool postool_find_category(postool_call_t *call, core_str_t category, uint32_t *group) {
    uint32_t number = pos_group_by_name(call->catalog, category);
    if (number == 0) number = category_of_key(call->catalog, category);
    if (number == 0) number = category_of_id(call->catalog, category);
    if (number != 0) {
        *group = number;
        return true;
    }
    postool_fail(call, "unknown category; list_categories shows them");
    return false;
}

bool postool_one_price(postool_call_t *call, const postool_args_t *args) {
    if (!(args->has_eur && args->has_cents)) return true;
    postool_fail(call, "give the price as price_eur or as price_cents, not both");
    return false;
}
