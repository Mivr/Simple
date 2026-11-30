#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

enum { PAGE_ROWS = 100, PRICE_ROOM = 24, GROUP_TEXT = 160 };

static const char *const k_sorted[] = {"api_key", "nonce", "signature", "ses", "sort", "order", "offset", "count"};
static const char *const k_add[] = {"api_key",
                                    "nonce",
                                    "signature",
                                    "ses",
                                    "SaleItemInventoryID",
                                    "SaleItemName",
                                    "SaleItemCashRegisterName",
                                    "SaleItemType",
                                    "SaleItemPrimaryMeasureUnitID",
                                    "SaleItemTaxGroupID",
                                    "SaleItemSellPrice",
                                    "SaleItemForbidSales",
                                    "SaleItemSaleItemGroupID"};
static const char *const k_update_order[] = {"SaleItemName", "SaleItemCashRegisterName", "SaleItemSellPrice",
                                             "SaleItemSaleItemGroupID", "SaleItemForbidSales"};

static void key(json_writer_t *writer, const char *name) { json_w_key(writer, core_str_from_cstr(name)); }

static void text_member(json_writer_t *writer, const char *name, const char *value) {
    key(writer, name);
    json_w_string(writer, core_str_from_cstr(value));
}

static void group_members(json_writer_t *writer, const ij_item_t *item) {
    static char ids[GROUP_TEXT], names[GROUP_TEXT];
    core_buf_t id_text, name_text;
    (void)core_buf_init(&id_text, ids, sizeof ids - 1);
    (void)core_buf_init(&name_text, names, sizeof names - 1);
    for (uint8_t index = 0; index < item->n_groups; index++) {
        if (index > 0) core_buf_put_str(&id_text, core_str_from_cstr(", "));
        if (index > 0) core_buf_put_str(&name_text, core_str_from_cstr(", "));
        core_buf_put_u64(&id_text, item->groups[index]);
        core_buf_put_str(&name_text, core_str_from_cstr(ij_group_name(item->groups[index])));
    }
    ids[id_text.len] = '\0';
    names[name_text.len] = '\0';
    text_member(writer, "SaleItemGroupID", ids);
    text_member(writer, "SaleItemGroupName", names);
}

static void write_item(json_writer_t *writer, const ij_item_t *item) {
    char price[PRICE_ROOM];
    ij_money_text(item->price_cents, 2, price, sizeof price);
    json_w_begin_object(writer);
    key(writer, "SaleItemID");
    json_w_u64(writer, item->ident);
    text_member(writer, "SaleItemStatus", item->deleted ? "Deleted" : "Normal");
    key(writer, "SaleItemForbidSales");
    json_w_u64(writer, item->forbid);
    text_member(writer, "SaleItemSellPrice", price);
    key(writer, "SaleItemTaxGroupID");
    json_w_u64(writer, item->tax_group);
    key(writer, "SaleItemPrimaryMeasureUnitID");
    json_w_u64(writer, item->unit);
    text_member(writer, "SaleItemInventoryID", item->inv);
    group_members(writer, item);
    text_member(writer, "SaleItemName", item->name);
    json_w_end_object(writer);
}

static size_t live_items(void) {
    size_t count = 0;
    for (size_t index = 0; index < ij_pos.n_items; index++) count += ij_pos.items[index].removed ? 0u : 1u;
    return count;
}

static bool paging_ok(const ij_form_t *form, int64_t *offset) {
    int64_t count = 0;
    const char *sort = ij_form_value(form, "sort"), *order = ij_form_value(form, "order");
    if (!ij_form_names(form, k_sorted, 8) || strcmp(sort, "SaleItemID") != 0 || strcmp(order, "ASC") != 0) {
        return false;
    }
    return ij_form_number(form, "offset", offset) && ij_form_number(form, "count", &count) && count == PAGE_ROWS;
}

bool ij_serve_items(const ij_form_t *form, core_buf_t *out) {
    json_writer_t writer;
    int64_t offset = 0, seen = 0, written = 0;
    if (!paging_ok(form, &offset)) return false;
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    key(&writer, "TotalRecords");
    json_w_u64(&writer, live_items());
    key(&writer, "Data");
    json_w_begin_array(&writer);
    for (size_t index = 0; index < ij_pos.n_items && written < PAGE_ROWS; index++) {
        if (ij_pos.items[index].removed || seen++ < offset) continue;
        write_item(&writer, &ij_pos.items[index]);
        written++;
    }
    json_w_end_array(&writer);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer);
}

static bool price_of(const char *text, int32_t *cents) {
    size_t len = strlen(text);
    int64_t value = 0;
    if (len < 4 || text[len - 3] != '.') return false;
    for (size_t pos = 0; pos < len; pos++) {
        if (pos == len - 3) continue;
        if (text[pos] < '0' || text[pos] > '9') return false;
        value = value * 10 + (text[pos] - '0');
    }
    *cents = (int32_t)value;
    return true;
}

static bool group_known(int64_t group) {
    const ij_group_t *known = group > 0 && group <= UINT32_MAX ? ij_group_of((uint32_t)group) : NULL;
    return known != NULL && !known->removed;
}

static bool inventory_free(const char *inv) {
    for (size_t index = 0; index < ij_pos.n_items; index++) {
        if (strcmp(ij_pos.items[index].inv, inv) == 0) return false;
    }
    return true;
}

static bool add_values(const ij_form_t *form, ij_item_t *item) {
    int64_t unit = 0, tax = 0, forbid = 0, group = 0;
    const char *name = ij_form_value(form, "SaleItemName"), *inv = ij_form_value(form, "SaleItemInventoryID");
    if (strcmp(name, ij_form_value(form, "SaleItemCashRegisterName")) != 0) return false;
    if (strcmp(ij_form_value(form, "SaleItemType"), "PRODUCT") != 0) return false;
    if (!ij_form_number(form, "SaleItemPrimaryMeasureUnitID", &unit) ||
        !ij_form_number(form, "SaleItemTaxGroupID", &tax)) {
        return false;
    }
    if (!ij_form_number(form, "SaleItemForbidSales", &forbid) || forbid > 1) return false;
    if (!ij_form_number(form, "SaleItemSaleItemGroupID", &group) || !group_known(group)) return false;
    if (!price_of(ij_form_value(form, "SaleItemSellPrice"), &item->price_cents)) return false;
    if (strlen(name) >= sizeof item->name || strlen(inv) >= sizeof item->inv) return false;
    memcpy(item->name, name, strlen(name));
    memcpy(item->inv, inv, strlen(inv));
    item->unit = (uint32_t)unit;
    item->tax_group = (uint32_t)tax;
    item->forbid = (uint8_t)forbid;
    item->groups[0] = (uint32_t)group;
    item->n_groups = 1;
    return true;
}

const char *ij_serve_add(const ij_form_t *form, core_buf_t *out) {
    json_writer_t writer;
    ij_item_t item;
    memset(&item, 0, sizeof item);
    if (!ij_form_names(form, k_add, 13) || ij_pos.n_items >= IJ_ITEMS_CAP || !add_values(form, &item)) {
        return "Invalid parameters";
    }
    if (!inventory_free(item.inv)) return "Inventory ID already exists";
    item.ident = ij_pos.next_item_id++;
    ij_pos.items[ij_pos.n_items++] = item;
    ij_pos.writes++;
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    key(&writer, "SaleItemID");
    json_w_u64(&writer, item.ident);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer) ? NULL : "Internal error";
}

static bool update_order_ok(const ij_form_t *form) {
    size_t next = 0;
    if (form->n_fields < 6) return false;
    for (size_t index = 0; index < 4; index++) {
        if (strcmp(form->fields[index].name, k_sorted[index]) != 0) return false;
    }
    if (strcmp(form->fields[4].name, "EditSaleItemID") != 0) return false;
    for (size_t index = 5; index < form->n_fields; index++) {
        while (next < 5 && strcmp(form->fields[index].name, k_update_order[next]) != 0) next++;
        if (next++ >= 5) return false;
    }
    return true;
}

static bool update_values(const ij_form_t *form, ij_item_t *item) {
    const char *name = ij_form_value(form, "SaleItemName"), *price = ij_form_value(form, "SaleItemSellPrice");
    int64_t group = 0, forbid = 0;
    if ((name == NULL) != (ij_form_value(form, "SaleItemCashRegisterName") == NULL)) return false;
    if (name != NULL &&
        (strlen(name) >= sizeof item->name || strcmp(name, ij_form_value(form, "SaleItemCashRegisterName")) != 0)) {
        return false;
    }
    if (name != NULL) {
        memset(item->name, 0, sizeof item->name);
        memcpy(item->name, name, strlen(name));
    }
    if (price != NULL && !price_of(price, &item->price_cents)) return false;
    if (ij_form_value(form, "SaleItemSaleItemGroupID") != NULL) {
        if (!ij_form_number(form, "SaleItemSaleItemGroupID", &group) || !group_known(group)) return false;
        item->groups[0] = (uint32_t)group;
        item->n_groups = 1;
    }
    if (ij_form_value(form, "SaleItemForbidSales") == NULL) return true;
    if (!ij_form_number(form, "SaleItemForbidSales", &forbid) || forbid > 1) return false;
    item->forbid = (uint8_t)forbid;
    return true;
}

const char *ij_serve_update(const ij_form_t *form, core_buf_t *out) {
    json_writer_t writer;
    int64_t ident = 0;
    ij_item_t *item, copy;
    if (!update_order_ok(form) || !ij_form_number(form, "EditSaleItemID", &ident)) return "Invalid parameters";
    item = ij_item_of((uint32_t)ident);
    if (item == NULL || item->removed) return "Sale item not found";
    copy = *item;
    if (!update_values(form, &copy)) return "Invalid parameters";
    *item = copy;
    ij_pos.writes++;
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer) ? NULL : "Internal error";
}
