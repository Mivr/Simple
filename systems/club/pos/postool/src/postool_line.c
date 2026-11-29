#include "systems/club/pos/postool/src/postool_internal.h"

enum { CENTS_PER_EURO = 100, CENTS_TENS = 10 };

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

void postool_put_text(core_buf_t *text, core_str_t value) {
    size_t index;
    for (index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        core_buf_put_char(text, byte < 0x20 || byte == 0x7F ? ' ' : (char)byte);
    }
}

void postool_put_amount(core_buf_t *text, int32_t price_cents) {
    int64_t cents = price_cents;
    if (cents < 0) {
        core_buf_put_char(text, '-');
        cents = -cents;
    }
    core_buf_put_u64(text, (uint64_t)(cents / CENTS_PER_EURO));
    core_buf_put_char(text, '.');
    core_buf_put_char(text, (char)('0' + (cents % CENTS_PER_EURO) / CENTS_TENS));
    core_buf_put_char(text, (char)('0' + cents % CENTS_TENS));
}

void postool_put_price(core_buf_t *text, int32_t price_cents) {
    postool_put_amount(text, price_cents);
    put_words(text, " EUR");
}

void postool_put_product_id(core_buf_t *text, uint32_t pos_id, uint32_t key) {
    if (pos_id != 0) {
        core_buf_put_u64(text, pos_id);
        return;
    }
    put_words(text, "new-");
    core_buf_put_u64(text, key);
}

void postool_put_group(core_buf_t *text, const pos_slice_t *catalog, uint32_t group) {
    core_str_t name = pos_group_name(catalog, group);
    if (name.len != 0) {
        postool_put_text(text, name);
        return;
    }
    put_words(text, "group ");
    core_buf_put_u64(text, group);
}

void postool_put_category(core_buf_t *text, const pos_slice_t *catalog, const pos_view_t *view) {
    uint8_t index;
    if (view->n_groups == 0) put_words(text, "no category");
    for (index = 0; index < view->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (index > 0) put_words(text, ", ");
        postool_put_group(text, catalog, view->groups[index]);
    }
}

void postool_put_reason(core_buf_t *text, core_str_t reason) {
    if (reason.len == 0) {
        put_words(text, "no reason given");
        return;
    }
    postool_put_text(text, reason);
}

static const char *sale_words(uint8_t sale) {
    if (sale == POS_SALE_RETIRED) return "retired";
    if (sale == POS_SALE_DELETED) return "deleted on the POS";
    if (sale == POS_SALE_GONE) return "gone from the POS";
    return "on sale";
}

static void put_sync(core_buf_t *text, const pos_view_t *view) {
    if (view->sync == POS_SYNC_ON_POS) put_words(text, "on the POS");
    if (view->sync == POS_SYNC_WAITING) put_words(text, "change waiting");
    if (view->sync == POS_SYNC_NONE) put_words(text, "-");
    if (view->sync != POS_SYNC_FAILED) return;
    put_words(text, "last change failed: ");
    postool_put_reason(text, view->reason);
}

void postool_put_product_line(core_buf_t *text, const pos_slice_t *catalog, const pos_view_t *view) {
    postool_put_product_id(text, view->pos_id, view->key);
    put_words(text, " | ");
    if (view->name.len == 0) put_words(text, "(no name)");
    postool_put_text(text, view->name);
    put_words(text, " | ");
    postool_put_price(text, view->price_cents);
    put_words(text, " | ");
    postool_put_category(text, catalog, view);
    put_words(text, " | ");
    put_words(text, sale_words(view->sale));
    put_words(text, " | ");
    put_sync(text, view);
    if ((view->flags & POS_FLAG_NAME_CUT) != 0) put_words(text, " | name shortened");
}

void postool_put_key_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t key) {
    pos_view_t view;
    if (pos_view(catalog, key, &view)) postool_put_product_line(text, catalog, &view);
}

void postool_put_count(core_buf_t *text, size_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    put_words(text, count == 1 ? one : many);
}
