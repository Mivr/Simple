#include "systems/club/pos/postool/src/postool_internal.h"

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void refuse_full(core_buf_t *text, uint8_t reason) {
    if (reason == POS_REJECT_ITEMS_FULL) {
        put_words(text, "the catalog holds ");
        core_buf_put_u64(text, POS_ITEMS_CAP);
        put_words(text, " products, the most it can.");
        return;
    }
    core_buf_put_u64(text, POS_CHANGES_CAP);
    put_words(text, " changes are waiting or failed, the most the catalog holds; get_product_change lists them.");
}

static void refuse_price(core_buf_t *text) {
    put_words(text, "the price must be from ");
    postool_put_amount(text, 0);
    put_words(text, " to ");
    postool_put_price(text, POS_PRICE_MAX_CENTS);
    core_buf_put_char(text, '.');
}

static void refuse_unused(core_buf_t *text, const char *field, uint32_t value) {
    put_words(text, "no product on the POS uses ");
    put_words(text, field);
    core_buf_put_u64(text, value);
    put_words(text, "; list_categories shows the values in use.");
}

static void refuse_no_defaults(core_buf_t *text, const pos_slice_t *catalog, uint32_t group) {
    put_words(text, "no product of ");
    postool_put_group(text, catalog, group);
    put_words(text, " is on the POS to copy the tax group and unit from; give tax_group and unit "
                    "(list_categories shows the values in use).");
}

static void refuse_duplicate(core_buf_t *text, const pos_slice_t *catalog, uint32_t other) {
    pos_view_t view;
    if (!pos_view(catalog, other, &view)) {
        put_words(text, "another product of that category already has that name.");
        return;
    }
    postool_put_product_id(text, view.pos_id, view.key);
    put_words(text, " in ");
    postool_put_category(text, catalog, &view);
    put_words(text, " already has that name.\n");
    postool_put_product_line(text, catalog, &view);
}

static void refuse_not_on_pos(core_buf_t *text, const pos_slice_t *catalog, uint32_t key) {
    pos_view_t view;
    if (!pos_view(catalog, key, &view)) {
        put_words(text, "the product is not on the POS and cannot be changed here.");
        return;
    }
    postool_put_product_id(text, view.pos_id, view.key);
    put_words(text, view.sale == POS_SALE_GONE ? " is gone from the POS" : " is deleted on the POS");
    put_words(text, " and cannot be changed here.");
}

static void refuse_gone_category(core_buf_t *text, uint32_t group) {
    put_words(text, "category ");
    postool_put_category_id(text, group);
    put_words(text, " is gone from the POS.");
}

static void refuse_other(core_buf_t *text, uint8_t reason) {
    put_words(text, "the catalog did not accept the request (reason ");
    core_buf_put_u64(text, reason);
    put_words(text, ").");
}

static bool refuse_known(postool_call_t *call, const pos_rejected_t *rejected, const postool_subject_t *subject) {
    core_buf_t *text = call->text;
    uint8_t reason = rejected->reason;
    if (reason == POS_REJECT_ITEMS_FULL || reason == POS_REJECT_CHANGES_FULL) refuse_full(text, reason);
    else if (reason == POS_REJECT_BAD_NAME) put_words(text, "the name is not valid text.");
    else if (reason == POS_REJECT_BAD_PRICE) refuse_price(text);
    else if (reason == POS_REJECT_UNKNOWN_ITEM) put_words(text, "unknown product.");
    else if (reason == POS_REJECT_UNKNOWN_GROUP) put_words(text, "unknown category.");
    else if (reason == POS_REJECT_UNKNOWN_TAX_GROUP) refuse_unused(text, "tax group ", subject->tax_group);
    else if (reason == POS_REJECT_UNKNOWN_UNIT) refuse_unused(text, "unit ", subject->unit);
    else if (reason == POS_REJECT_NO_DEFAULTS) refuse_no_defaults(text, call->catalog, subject->group);
    else if (reason == POS_REJECT_DUPLICATE_NAME) refuse_duplicate(text, call->catalog, rejected->other);
    else if (reason == POS_REJECT_NOT_ON_POS) refuse_not_on_pos(text, call->catalog, subject->key);
    else if (reason == POS_REJECT_CATEGORY_GONE) refuse_gone_category(text, subject->group);
    else return false;
    return true;
}

void postool_refuse(postool_call_t *call, const pos_rejected_t *rejected, const postool_subject_t *subject) {
    *call->is_error = true;
    put_words(call->text, "Refused: ");
    if (!refuse_known(call, rejected, subject)) refuse_other(call->text, rejected->reason);
}
