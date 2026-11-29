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

bool postool_find_category(postool_call_t *call, core_str_t category, uint32_t *group) {
    pos_group_info_t info;
    uint32_t number = pos_group_by_name(call->catalog, category);
    if (number == 0 && postool_digits(category, &number) && !pos_group_info(call->catalog, number, &info)) number = 0;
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
