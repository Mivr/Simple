#include <string.h>

#include "systems/club/pos/postool/src/postool_internal.h"

static void copy_name(char name[POS_NAME_BYTES], core_str_t value) {
    memset(name, 0, POS_NAME_BYTES);
    memcpy(name, value.ptr, value.len < POS_NAME_BYTES ? value.len : POS_NAME_BYTES);
}

static bool add_cross_rules(postool_call_t *call, const postool_args_t *args) {
    if (!postool_one_price(call, args)) return false;
    if (args->has_eur || args->has_cents) return true;
    postool_fail(call, "give the price as price_eur or as price_cents");
    return false;
}

void postool_add_product(postool_call_t *call, const postool_args_t *args) {
    pos_request_add_t add;
    postool_subject_t subject;
    memset(&add, 0, sizeof add);
    memset(&subject, 0, sizeof subject);
    if (!add_cross_rules(call, args) || !postool_find_category(call, args->category, &add.group)) return;
    add.price_cents = args->price_cents;
    add.tax_group = args->tax_group;
    add.unit = args->unit;
    copy_name(add.name, args->name);
    subject.group = add.group;
    subject.tax_group = add.tax_group;
    subject.unit = add.unit;
    postool_request(call, POS_REQUEST_ADD, &add, sizeof add, &subject);
}

static bool update_cross_rules(postool_call_t *call, const postool_args_t *args) {
    if (!postool_one_price(call, args)) return false;
    if (args->has_name || args->has_category || args->has_eur || args->has_cents) return true;
    postool_fail(call, "give at least one of name, category, price_eur and price_cents");
    return false;
}

static void submit_change(postool_call_t *call, const pos_request_change_t *change) {
    postool_subject_t subject;
    memset(&subject, 0, sizeof subject);
    subject.key = change->key;
    subject.group = change->group;
    postool_request(call, POS_REQUEST_CHANGE, change, sizeof *change, &subject);
}

void postool_update_product(postool_call_t *call, const postool_args_t *args) {
    pos_request_change_t change;
    memset(&change, 0, sizeof change);
    if (!update_cross_rules(call, args) || !postool_find_product(call, args, &change.key)) return;
    if (args->has_category && !postool_find_category(call, args->category, &change.group)) return;
    if (args->has_name) {
        change.mask |= POS_FIELD_NAME;
        copy_name(change.name, args->name);
    }
    if (args->has_category) change.mask |= POS_FIELD_GROUP;
    if (args->has_eur || args->has_cents) {
        change.mask |= POS_FIELD_PRICE;
        change.price_cents = args->price_cents;
    }
    submit_change(call, &change);
}

static void change_sales(postool_call_t *call, const postool_args_t *args, uint8_t forbid) {
    pos_request_change_t change;
    memset(&change, 0, sizeof change);
    if (!postool_find_product(call, args, &change.key)) return;
    change.mask = POS_FIELD_SALES;
    change.forbid = forbid;
    submit_change(call, &change);
}

void postool_remove_product(postool_call_t *call, const postool_args_t *args) {
    change_sales(call, args, 1);
}

void postool_restore_product(postool_call_t *call, const postool_args_t *args) {
    change_sales(call, args, 0);
}
