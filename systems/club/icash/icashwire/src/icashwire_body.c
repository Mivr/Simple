#include "lib/fmt/pct/pct.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum { CENTS_PER_EURO = 100 };

static const char sell_types[] = "Sell,ReturnClient";

static void put_name(icash_form_t *form, const char *name) {
    if (!form->first) core_buf_put_char(form->buf, '&');
    form->first = false;
    core_buf_put_str(form->buf, core_str_from_cstr(name));
    core_buf_put_char(form->buf, '=');
}

bool icash_form_put(icash_form_t *form, const char *name, core_str_t value) {
    put_name(form, name);
    return url_pct_encode(form->buf, value) == URL_OK;
}

bool icash_form_u64(icash_form_t *form, const char *name, uint64_t value) {
    put_name(form, name);
    core_buf_put_u64(form->buf, value);
    return !core_buf_overflow(form->buf);
}

bool icash_form_cents(icash_form_t *form, const char *name, int32_t cents) {
    int64_t magnitude = cents < 0 ? -(int64_t)cents : (int64_t)cents;
    put_name(form, name);
    if (cents < 0) core_buf_put_char(form->buf, '-');
    core_buf_put_u64(form->buf, (uint64_t)(magnitude / CENTS_PER_EURO));
    core_buf_put_char(form->buf, '.');
    core_buf_put_char(form->buf, (char)('0' + magnitude % CENTS_PER_EURO / 10));
    core_buf_put_char(form->buf, (char)('0' + magnitude % 10));
    return !core_buf_overflow(form->buf);
}

static bool form_i32(icash_form_t *form, const char *name, int32_t value) {
    int64_t magnitude = value < 0 ? -(int64_t)value : (int64_t)value;
    put_name(form, name);
    if (value < 0) core_buf_put_char(form->buf, '-');
    core_buf_put_u64(form->buf, (uint64_t)magnitude);
    return !core_buf_overflow(form->buf);
}

static bool put_text(icash_form_t *form, const char *name, const char *value) {
    return icash_form_put(form, name, core_str_from_cstr(value));
}

static bool page_tail(icash_form_t *form, const char *sort, const icash_arg_t *arg) {
    bool fine = sort == NULL || (put_text(form, "sort", sort) && put_text(form, "order", "ASC"));
    return fine && icash_form_u64(form, "offset", arg->offset) && icash_form_u64(form, "count", ICASH_PAGE_ROWS);
}

static bool items_body(icash_form_t *form, const icash_arg_t *arg) {
    bool sorted = (arg->flags & ICASH_ARG_SORT_OFF) == 0;
    return page_tail(form, sorted ? "SaleItemID" : NULL, arg);
}

static bool operations_head(icash_form_t *form, const char *status) {
    return put_text(form, "OperationStatus", status) && put_text(form, "OperationType", sell_types);
}

static bool completed_body(icash_form_t *form, const icash_arg_t *arg, const char *from) {
    core_str_t from_text = {from, ICASH_LOCAL_TEXT_BYTES};
    return operations_head(form, "NORMAL") && icash_form_put(form, "OperationCompleteDateFrom", from_text) &&
           page_tail(form, "OperationCompleteDate", arg);
}

static bool deleted_body(icash_form_t *form, const icash_arg_t *arg, const char *from) {
    core_str_t from_text = {from, ICASH_LOCAL_TEXT_BYTES};
    return operations_head(form, "DELETED") && icash_form_put(form, "OperationCreateDateFrom", from_text) &&
           page_tail(form, "OperationID", arg);
}

static bool open_body(icash_form_t *form, const icash_arg_t *arg) {
    return operations_head(form, "POS_OPEN") && page_tail(form, "OperationID", arg);
}

static bool names_twice(icash_form_t *form, core_str_t name) {
    return icash_form_put(form, "SaleItemName", name) && icash_form_put(form, "SaleItemCashRegisterName", name);
}

static bool add_body(icash_form_t *form, const pos_change_info_t *change) {
    return icash_form_put(form, "SaleItemInventoryID", change->inv) && names_twice(form, change->name) &&
           put_text(form, "SaleItemType", "PRODUCT") &&
           icash_form_u64(form, "SaleItemPrimaryMeasureUnitID", change->unit) &&
           icash_form_u64(form, "SaleItemTaxGroupID", change->tax_group) &&
           icash_form_cents(form, "SaleItemSellPrice", change->price_cents) &&
           icash_form_u64(form, "SaleItemForbidSales", change->forbid) &&
           icash_form_u64(form, "SaleItemSaleItemGroupID", change->group);
}

static bool masked(const pos_change_info_t *change, uint8_t field) {
    return (change->mask & field) != 0;
}

static bool update_body(icash_form_t *form, const pos_change_info_t *change) {
    bool fine = icash_form_u64(form, "EditSaleItemID", change->pos_id);
    if (fine && masked(change, POS_FIELD_NAME)) fine = names_twice(form, change->name);
    if (fine && masked(change, POS_FIELD_PRICE)) fine = icash_form_cents(form, "SaleItemSellPrice", change->price_cents);
    if (fine && masked(change, POS_FIELD_GROUP)) fine = icash_form_u64(form, "SaleItemSaleItemGroupID", change->group);
    if (fine && masked(change, POS_FIELD_SALES)) fine = icash_form_u64(form, "SaleItemForbidSales", change->forbid);
    return fine;
}

bool icash_body_op(icash_form_t *form, uint16_t operation, const icash_arg_t *arg, core_str_t ses, const char *from,
                   const pos_change_info_t *change) {
    if (!icash_form_put(form, "ses", ses)) return false;
    switch (operation) {
    case ICASH_OP_ITEMS: return items_body(form, arg);
    case ICASH_OP_COMPLETED: return completed_body(form, arg, from);
    case ICASH_OP_DELETED: return deleted_body(form, arg, from);
    case ICASH_OP_OPEN: return open_body(form, arg);
    case ICASH_OP_RECEIPT: return icash_form_u64(form, "OperationID", arg->id);
    case ICASH_OP_ADD: return add_body(form, change);
    case ICASH_OP_UPDATE: return update_body(form, change);
    case ICASH_OP_GROUPS: return page_tail(form, "SaleItemGroupID", arg);
    default: return false;
    }
}

static bool group_add_body(icash_form_t *form, const pos_category_push_t *push) {
    bool fine = icash_form_put(form, "SaleItemGroupName", push->name);
    if (fine && push->send_order) fine = form_i32(form, "SaleItemGroupOrder", push->order);
    return fine;
}

static bool group_update_body(icash_form_t *form, const pos_category_push_t *push) {
    return icash_form_u64(form, "EditSaleItemGroupID", push->group) &&
           icash_form_put(form, "SaleItemGroupName", push->name) && form_i32(form, "SaleItemGroupOrder", push->order);
}

bool icash_body_group(icash_form_t *form, uint16_t operation, core_str_t ses, const pos_category_push_t *push) {
    if (!icash_form_put(form, "ses", ses)) return false;
    if (operation == ICASH_OP_GROUP_ADD) return group_add_body(form, push);
    return operation == ICASH_OP_GROUP_UPDATE && group_update_body(form, push);
}
