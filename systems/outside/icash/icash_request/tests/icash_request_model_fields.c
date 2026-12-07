#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_model.h"

enum { LOCAL_BYTES = 19, WEEK_S = 604800, DAY_S = 86400, GROUP_TOP = 0x7FFFFFFF };

static void literal(model_writer *writer, const char *name, const char *value) {
    model_field_text(writer, name, value, strlen(value));
}

static void page(model_writer *writer, const char *sort, const icash_arg *arg) {
    if (sort != NULL) {
        literal(writer, "sort", sort);
        literal(writer, "order", "ASC");
    }
    model_field_number(writer, "offset", arg->offset);
    model_field_number(writer, "count", 100);
}

static bool dated(model_writer *writer, const char *status, const char *from_name, const icash_arg *arg) {
    char local[LOCAL_BYTES];
    int64_t from = arg->from_utc;
    bool deleted = strcmp(status, "DELETED") == 0;
    if (from <= 0) from = arg->now_utc - (deleted ? DAY_S : WEEK_S);
    if (!icash_request_model_local(from, local)) return false;
    literal(writer, "OperationStatus", status);
    literal(writer, "OperationType", "Sell,ReturnClient");
    model_field_text(writer, from_name, local, sizeof local);
    page(writer, deleted ? "OperationID" : "OperationCompleteDate", arg);
    return true;
}

static void signed_field(model_writer *writer, const char *name, int64_t value, bool cents) {
    uint64_t magnitude = value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
    char tail[4] = {'.', (char)('0' + magnitude % 100 / 10), (char)('0' + magnitude % 10), '\0'};
    icash_request_model_text(writer, "&");
    icash_request_model_text(writer, name);
    icash_request_model_text(writer, "=");
    model_number(writer, cents ? magnitude / 100 : magnitude, value < 0);
    if (cents) icash_request_model_text(writer, tail);
}

static void names_twice(model_writer *writer, core_str_t name) {
    model_field_text(writer, "SaleItemName", name.ptr, name.len);
    model_field_text(writer, "SaleItemCashRegisterName", name.ptr, name.len);
}

static void add(model_writer *writer, const outside_money_change_info *info) {
    model_field_text(writer, "SaleItemInventoryID", info->inv.ptr, info->inv.len);
    names_twice(writer, info->name);
    literal(writer, "SaleItemType", "PRODUCT");
    model_field_number(writer, "SaleItemPrimaryMeasureUnitID", info->unit);
    model_field_number(writer, "SaleItemTaxGroupID", info->tax_group);
    signed_field(writer, "SaleItemSellPrice", info->price_cents, true);
    model_field_number(writer, "SaleItemForbidSales", info->forbid);
    model_field_number(writer, "SaleItemSaleItemGroupID", info->group);
}

static void update(model_writer *writer, const outside_money_change_info *info) {
    model_field_number(writer, "EditSaleItemID", info->pos_id);
    if ((info->mask & POS_FIELD_NAME) != 0) names_twice(writer, info->name);
    if ((info->mask & POS_FIELD_PRICE) != 0) signed_field(writer, "SaleItemSellPrice", info->price_cents, true);
    if ((info->mask & POS_FIELD_GROUP) != 0) model_field_number(writer, "SaleItemSaleItemGroupID", info->group);
    if ((info->mask & POS_FIELD_SALES) != 0) model_field_number(writer, "SaleItemForbidSales", info->forbid);
}

static bool push(model_writer *writer, const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    outside_money_change_info info;
    bool adding = operation == ICASH_OP_ADD;
    if (!outside_money_change_get(money, arg->item_id, &info) || info.state != POS_STATE_WAITING) return false;
    if (info.rev != arg->rev || info.group >= POS_GROUP_LOCAL || (info.pos_id == 0) != adding) return false;
    if (adding) add(writer, &info);
    else update(writer, &info);
    return true;
}

static bool group_matches(const outside_money_push *entry, bool adding, const icash_arg *arg) {
    if (adding) return entry->kind == POS_CHANGE_ADD && arg->group == 0;
    if (entry->kind != POS_CHANGE_UPDATE) return false;
    return entry->group != 0 && entry->group <= GROUP_TOP && entry->group == arg->group;
}

static bool group_write(model_writer *writer, const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    outside_money_push entry;
    bool adding = operation == ICASH_OP_GROUP_ADD;
    if (!outside_money_category_push(money, arg->item_id, &entry) || entry.state != POS_STATE_WAITING) return false;
    if (entry.rev != arg->rev || !entry.pushable || !group_matches(&entry, adding, arg)) return false;
    if (!adding) model_field_number(writer, "EditSaleItemGroupID", entry.group);
    model_field_text(writer, "SaleItemGroupName", entry.name.ptr, entry.name.len);
    if (entry.send_order) signed_field(writer, "SaleItemGroupOrder", entry.order, false);
    return true;
}

bool model_fields(model_writer *writer, const outside_money_money *money, uint16_t operation, const icash_arg *arg) {
    bool sorted = (arg->flags & 1) == 0;
    switch (operation) {
    case ICASH_OP_ITEMS: page(writer, sorted ? "SaleItemID" : NULL, arg); return true;
    case ICASH_OP_COMPLETED: return dated(writer, "NORMAL", "OperationCompleteDateFrom", arg);
    case ICASH_OP_DELETED: return dated(writer, "DELETED", "OperationCreateDateFrom", arg);
    case ICASH_OP_OPEN:
        literal(writer, "OperationStatus", "POS_OPEN");
        literal(writer, "OperationType", "Sell,ReturnClient");
        page(writer, "OperationID", arg);
        return true;
    case ICASH_OP_RECEIPT: model_field_number(writer, "OperationID", arg->item_id); return true;
    case ICASH_OP_GROUPS: page(writer, "SaleItemGroupID", arg); return true;
    case ICASH_OP_ADD:
    case ICASH_OP_UPDATE: return push(writer, money, operation, arg);
    default: return group_write(writer, money, operation, arg);
    }
}
