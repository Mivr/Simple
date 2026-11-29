#include "systems/club/pos/postool/src/postool_internal.h"

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_quoted_name(core_buf_t *text, const pos_change_info_t *change) {
    put_words(text, "name \"");
    postool_put_text(text, change->name);
    core_buf_put_char(text, '"');
}

static void put_addition(core_buf_t *text, const pos_slice_t *catalog, const pos_change_info_t *change) {
    put_words(text, "add with ");
    put_quoted_name(text, change);
    put_words(text, ", category ");
    postool_put_group(text, catalog, change->group);
    put_words(text, ", price ");
    postool_put_price(text, change->price_cents);
    put_words(text, ", tax group ");
    core_buf_put_u64(text, change->tax_group);
    put_words(text, ", unit ");
    core_buf_put_u64(text, change->unit);
    put_words(text, ", inventory number ");
    postool_put_text(text, change->inv);
    if (change->forbid != 0) put_words(text, ", off sale");
}

static void separate(core_buf_t *text, bool *first) {
    if (!*first) put_words(text, ", ");
    *first = false;
}

static void put_update(core_buf_t *text, const pos_slice_t *catalog, const pos_change_info_t *change) {
    bool first = true;
    if ((change->mask & POS_FIELD_NAME) != 0) {
        separate(text, &first);
        put_quoted_name(text, change);
    }
    if ((change->mask & POS_FIELD_GROUP) != 0) {
        separate(text, &first);
        put_words(text, "category ");
        postool_put_group(text, catalog, change->group);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) {
        separate(text, &first);
        put_words(text, "price ");
        postool_put_price(text, change->price_cents);
    }
    if ((change->mask & POS_FIELD_SALES) != 0) {
        separate(text, &first);
        put_words(text, change->forbid != 0 ? "off sale" : "back on sale");
    }
}

void postool_put_requested(core_buf_t *text, const pos_slice_t *catalog, const pos_change_info_t *change) {
    if (change->kind == POS_CHANGE_ADD) {
        put_addition(text, catalog, change);
        return;
    }
    put_update(text, catalog, change);
}
