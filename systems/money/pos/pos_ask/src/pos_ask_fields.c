#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argnum/argnum.h"
#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static const char pos_ask_name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";

static const char pos_ask_product_rule[] = "product_id must be an id from list_products, for example 17 or new-231";

static const char pos_ask_eur_rule[] =
    "price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50";

static const char pos_ask_cents_rule[] =
    "price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR";

_Static_assert(POS_NAME_BYTES == 56, "the name rule names 56 bytes and 28 Cyrillic letters");
_Static_assert(POS_PRICE_MAX_CENTS == 100000, "the price rules name 1000 euro and 100000 cents");
_Static_assert(POS_CATEGORY_ORDER_MAX == 9999, "the order rule names 9999");

const args_field pos_ask_name_required = {.name = "name", .missing = "name is required", .wrong = pos_ask_name_rule,
                                          .bad = NULL, .low = 0, .high = 0};

const args_field pos_ask_name_optional = {.name = "name", .missing = NULL, .wrong = pos_ask_name_rule, .bad = NULL,
                                          .low = 0, .high = 0};

const args_field pos_ask_category_required = {.name = "category", .missing = "category is required",
                                              .wrong = "category must be a string", .bad = NULL, .low = 0, .high = 0};

const args_field pos_ask_category_optional = {.name = "category", .missing = NULL,
                                              .wrong = "category must be a string", .bad = NULL, .low = 0, .high = 0};

const args_field pos_ask_product_required = {.name = "product_id", .missing = "product_id is required",
                                             .wrong = pos_ask_product_rule, .bad = NULL, .low = 0, .high = 0};

const args_field pos_ask_product_optional = {.name = "product_id", .missing = NULL, .wrong = pos_ask_product_rule,
                                             .bad = NULL, .low = 0, .high = 0};

const args_field pos_ask_order_field = {.name = "order", .missing = NULL,
                                        .wrong = "order must be a whole number from 0 to 9999", .bad = NULL, .low = 0,
                                        .high = POS_CATEGORY_ORDER_MAX};

static const args_field pos_ask_eur_field = {.name = "price_eur", .missing = NULL, .wrong = pos_ask_eur_rule,
                                             .bad = NULL, .low = 0, .high = POS_PRICE_MAX_CENTS};

static const args_field pos_ask_cents_field = {.name = "price_cents", .missing = NULL, .wrong = pos_ask_cents_rule,
                                               .bad = NULL, .low = 0, .high = POS_PRICE_MAX_CENTS};

static bool pos_ask_name_ok(core_str_t name) {
    if (name.len == 0u || name.len > POS_NAME_BYTES) return false;
    for (size_t index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte < 0x20u || byte == 0x7Fu) return false;
    }
    return true;
}

args_rc pos_ask_name(const pos_ask_run *run, const args_field *field, core_str_t *name) {
    core_str_t written = {NULL, 0};
    args_rc given = args_string(run->reader, field, &written);
    if (given != ARGS_GIVEN) return given;
    written = core_str_trim(written);
    if (!pos_ask_name_ok(written)) {
        args_fail(run->reader, pos_ask_name_rule);
        return ARGS_FAILED;
    }
    *name = written;
    return ARGS_GIVEN;
}

void pos_ask_prices(const pos_ask_run *run, pos_ask_product_fields *fields) {
    fields->eur_given = argnum_pos_price(run->reader, &pos_ask_eur_field, &fields->euro_cents);
    fields->cents_given = args_u64(run->reader, &pos_ask_cents_field, &fields->cents);
}

bool pos_ask_one_price(const pos_ask_run *run, const pos_ask_product_fields *fields) {
    if (fields->eur_given != ARGS_GIVEN || fields->cents_given != ARGS_GIVEN) return true;
    args_fail(run->reader, "give the price as price_eur or as price_cents, not both");
    return false;
}

void pos_ask_copy_name(char name[POS_NAME_BYTES], core_str_t text) {
    memset(name, 0, POS_NAME_BYTES);
    if (text.ptr != NULL && text.len <= POS_NAME_BYTES) memcpy(name, text.ptr, text.len);
}
