#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_part.h"

static bool change_ok(const outside_money_money *money, const icash_request_work *work, outside_money_change_info *info) {
    if (!outside_money_change_get(money, work->arg.item_id, info)) return false;
    if (info->state != POS_STATE_WAITING || info->rev != work->arg.rev || outside_money_group_is_local(info->group)) {
        return false;
    }
    return work->operation == ICASH_OP_ADD ? info->pos_id == 0 : info->pos_id != 0;
}

static void names_twice(core_buf_t *form, core_str_t name) {
    icash_request_form_text(form, "SaleItemName", name);
    icash_request_form_text(form, "SaleItemCashRegisterName", name);
}

static void add_fields(core_buf_t *form, const outside_money_change_info *info) {
    icash_request_form_text(form, "SaleItemInventoryID", info->inv);
    names_twice(form, info->name);
    icash_request_form_literal(form, "SaleItemType", "PRODUCT");
    icash_request_form_number(form, "SaleItemPrimaryMeasureUnitID", info->unit);
    icash_request_form_number(form, "SaleItemTaxGroupID", info->tax_group);
    icash_request_form_cents(form, "SaleItemSellPrice", info->price_cents);
    icash_request_form_number(form, "SaleItemForbidSales", info->forbid);
    icash_request_form_number(form, "SaleItemSaleItemGroupID", info->group);
}

static bool masked(const outside_money_change_info *info, uint8_t field) {
    return (info->mask & field) != 0;
}

static void update_fields(core_buf_t *form, const outside_money_change_info *info) {
    icash_request_form_number(form, "EditSaleItemID", info->pos_id);
    if (masked(info, POS_FIELD_NAME)) names_twice(form, info->name);
    if (masked(info, POS_FIELD_PRICE)) icash_request_form_cents(form, "SaleItemSellPrice", info->price_cents);
    if (masked(info, POS_FIELD_GROUP)) icash_request_form_number(form, "SaleItemSaleItemGroupID", info->group);
    if (masked(info, POS_FIELD_SALES)) icash_request_form_number(form, "SaleItemForbidSales", info->forbid);
}

bool icash_request_push_fields(icash_request_work *work, const outside_money_money *money) {
    outside_money_change_info info;
    memset(&info, 0, sizeof info);
    if (!change_ok(money, work, &info)) return false;
    if (work->operation == ICASH_OP_ADD) add_fields(&work->fields, &info);
    else update_fields(&work->fields, &info);
    return true;
}

static bool group_update_ok(const outside_money_push *push, const icash_arg *arg) {
    if (push->kind != POS_CHANGE_UPDATE || push->group == 0) return false;
    return push->group <= (uint32_t)ICASH_REQUEST_GROUP_ID_MAX && push->group == arg->group;
}

static bool group_ok(const outside_money_money *money, const icash_request_work *work, outside_money_push *push) {
    if (!outside_money_category_push(money, work->arg.item_id, push)) return false;
    if (push->state != POS_STATE_WAITING || push->rev != work->arg.rev || !push->pushable) return false;
    if (work->operation == ICASH_OP_GROUP_ADD) return push->kind == POS_CHANGE_ADD && work->arg.group == 0;
    return group_update_ok(push, &work->arg);
}

bool icash_request_group_fields(icash_request_work *work, const outside_money_money *money) {
    outside_money_push push;
    memset(&push, 0, sizeof push);
    if (!group_ok(money, work, &push)) return false;
    if (work->operation == ICASH_OP_GROUP_UPDATE) {
        icash_request_form_number(&work->fields, "EditSaleItemGroupID", push.group);
    }
    icash_request_form_text(&work->fields, "SaleItemGroupName", push.name);
    if (push.send_order) icash_request_form_signed(&work->fields, "SaleItemGroupOrder", push.order);
    return true;
}
