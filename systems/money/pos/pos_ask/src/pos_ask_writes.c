#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static const char *const pos_ask_add_names[] = {"name", "category", "price_eur", "price_cents", "tax_group", "unit"};

static const args_keys pos_ask_add_keys = {
    .names = pos_ask_add_names, .count = 6, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are name, category, price_eur, price_cents, tax_group and unit",
    .after = ""};

static const char *const pos_ask_update_names[] = {"product_id", "name", "category", "price_eur", "price_cents"};

static const args_keys pos_ask_update_keys = {
    .names = pos_ask_update_names, .count = 5, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are product_id, name, category, price_eur and price_cents", .after = ""};

static const char *const pos_ask_product_names[] = {"product_id"};

static const args_keys pos_ask_product_keys = {.names = pos_ask_product_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                               .before = "unknown argument; the arguments are product_id", .after = ""};

static const args_field pos_ask_tax_group_field = {.name = "tax_group", .missing = NULL,
                                                   .wrong = "tax_group must be a positive integer", .bad = NULL,
                                                   .low = 1, .high = UINT32_MAX};

static const args_field pos_ask_unit_field = {.name = "unit", .missing = NULL,
                                              .wrong = "unit must be a positive integer", .bad = NULL, .low = 1,
                                              .high = UINT32_MAX};

typedef struct pos_ask_adding {
    pos_ask_product_fields fields;
    uint64_t tax_group;
    uint64_t unit;
} pos_ask_adding;

static int32_t pos_ask_price_of(const pos_ask_product_fields *fields) {
    if (fields->eur_given == ARGS_GIVEN) return (int32_t)fields->euro_cents;
    return (int32_t)fields->cents;
}

static bool pos_ask_priced(const pos_ask_product_fields *fields) {
    return fields->eur_given == ARGS_GIVEN || fields->cents_given == ARGS_GIVEN;
}

static void pos_ask_add_args(const pos_ask_run *run, pos_ask_adding *adding) {
    pos_ask_product_fields *fields = &adding->fields;
    (void)args_known(run->reader, &pos_ask_add_keys);
    fields->name_given = pos_ask_name(run, &pos_ask_name_required, &fields->name);
    fields->category_given = argpick_category(run->reader, &pos_ask_category_required, &fields->category);
    pos_ask_prices(run, fields);
    (void)args_u64(run->reader, &pos_ask_tax_group_field, &adding->tax_group);
    (void)args_u64(run->reader, &pos_ask_unit_field, &adding->unit);
    if (args_failing(run->reader) || !pos_ask_one_price(run, fields)) return;
    if (!pos_ask_priced(fields)) args_fail(run->reader, "give the price as price_eur or as price_cents");
}

void pos_ask_add_product(const pos_ask_run *run) {
    pos_ask_adding adding = {.tax_group = 0, .unit = 0};
    pos_request_add request = {.call = *run->call};
    pos_ask_add_args(run, &adding);
    if (!args_failing(run->reader)) request.group = pos_ask_find_category(run, &adding.fields.category);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    request.price_cents = pos_ask_price_of(&adding.fields);
    request.tax_group = (uint32_t)adding.tax_group;
    request.unit = (uint32_t)adding.unit;
    pos_ask_copy_name(request.name, adding.fields.name);
    (void)pos_ask_emit_pos_request_add(run->out, &request);
}

static bool pos_ask_changes_something(const pos_ask_product_fields *fields) {
    return fields->name_given == ARGS_GIVEN || fields->category_given == ARGS_GIVEN || pos_ask_priced(fields);
}

static void pos_ask_update_args(const pos_ask_run *run, pos_ask_product_fields *fields, uint64_t *product) {
    (void)args_known(run->reader, &pos_ask_update_keys);
    (void)argtext_product_id(run->reader, &pos_ask_product_required, product);
    fields->name_given = pos_ask_name(run, &pos_ask_name_optional, &fields->name);
    fields->category_given = argpick_category(run->reader, &pos_ask_category_optional, &fields->category);
    pos_ask_prices(run, fields);
    if (args_failing(run->reader) || !pos_ask_one_price(run, fields)) return;
    if (!pos_ask_changes_something(fields)) {
        args_fail(run->reader, "give at least one of name, category, price_eur and price_cents");
    }
}

static void pos_ask_fill_change(pos_request_change *request, const pos_ask_product_fields *fields) {
    if (fields->name_given == ARGS_GIVEN) {
        request->mask |= POS_FIELD_NAME;
        pos_ask_copy_name(request->name, fields->name);
    }
    if (fields->category_given == ARGS_GIVEN) request->mask |= POS_FIELD_GROUP;
    if (pos_ask_priced(fields)) {
        request->mask |= POS_FIELD_PRICE;
        request->price_cents = pos_ask_price_of(fields);
    }
}

void pos_ask_update_product(const pos_ask_run *run) {
    pos_ask_product_fields fields = {.name_given = ARGS_ABSENT};
    pos_request_change request = {.call = *run->call};
    uint64_t product = 0;
    pos_ask_update_args(run, &fields, &product);
    if (!args_failing(run->reader)) request.key = pos_ask_find_product(run, product);
    if (!args_failing(run->reader) && fields.category_given == ARGS_GIVEN) {
        request.group = pos_ask_find_category(run, &fields.category);
    }
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    pos_ask_fill_change(&request, &fields);
    (void)pos_ask_emit_pos_request_change(run->out, &request);
}

static void pos_ask_sales(const pos_ask_run *run, uint8_t forbid) {
    pos_request_change request = {.call = *run->call, .mask = POS_FIELD_SALES, .forbid = forbid};
    uint64_t product = 0;
    (void)args_known(run->reader, &pos_ask_product_keys);
    (void)argtext_product_id(run->reader, &pos_ask_product_required, &product);
    if (!args_failing(run->reader)) request.key = pos_ask_find_product(run, product);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    (void)pos_ask_emit_pos_request_change(run->out, &request);
}

void pos_ask_remove_product(const pos_ask_run *run) {
    pos_ask_sales(run, 1);
}

void pos_ask_restore_product(const pos_ask_run *run) {
    pos_ask_sales(run, 0);
}
