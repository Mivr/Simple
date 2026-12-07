#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

static char doc[BENCH_DOC_BYTES];
static size_t doc_length;
static bool first;

static const char *const bulmar_keys[4] = {
    "SaleItemGroupBulmarCreditSmetka",
    "SaleItemGroupBulmarCreditSubSmetka",
    "SaleItemGroupBulmarDebitSmetka",
    "SaleItemGroupBulmarDebitSubSmetka",
};

void menu_bench_doc_begin(void) {
    doc_length = 0;
    doc[0] = 0;
    first = true;
}

void menu_bench_doc_put(const char *text) {
    size_t length = strlen(text);
    if (length > sizeof doc - 1u - doc_length) length = sizeof doc - 1u - doc_length;
    memcpy(doc + doc_length, text, length);
    doc_length += length;
    doc[doc_length] = 0;
}

const char *menu_bench_doc(void) {
    return doc;
}

static void field(const char *key, const char *value) {
    if (key == NULL || value == NULL) return;
    menu_bench_doc_put(first ? "'" : ",'");
    first = false;
    menu_bench_doc_put(key);
    menu_bench_doc_put("':");
    menu_bench_doc_put(value);
}

static void list_begin(const char *total) {
    menu_bench_doc_begin();
    menu_bench_doc_put("{'status':1,'data':{");
    if (total != NULL) {
        menu_bench_doc_put("'TotalRecords':");
        menu_bench_doc_put(total);
        menu_bench_doc_put(",");
    }
    menu_bench_doc_put("'Data':[");
    first = true;
}

static void separate(void) {
    if (!first) menu_bench_doc_put(",");
}

bench_item bench_item_row(const char *pos_id) {
    bench_item row = {pos_id, "'Normal'", "0", "'6.500000'", "2", "1", "'1041'", "'9'", "'Напитки'", "'Лимонада'"};
    return row;
}

void bench_items_begin(const char *total) {
    list_begin(total);
}

void bench_items_add(const bench_item *row) {
    separate();
    menu_bench_doc_put("{");
    first = true;
    field("SaleItemID", row->pos_id);
    field("SaleItemStatus", row->status);
    field("SaleItemForbidSales", row->forbid);
    field("SaleItemSellPrice", row->price);
    field("SaleItemTaxGroupID", row->tax);
    field("SaleItemPrimaryMeasureUnitID", row->unit);
    field("SaleItemInventoryID", row->inv);
    field("SaleItemGroupID", row->groups);
    field("SaleItemGroupName", row->names);
    field("SaleItemName", row->name);
    menu_bench_doc_put("}");
    first = false;
}

bench_parsed bench_items_finish(const icash_arg *arg) {
    menu_bench_doc_put("]}}");
    return menu_bench_parse(ICASH_OP_ITEMS, arg, doc);
}

bench_group bench_group_row(const char *group_id, const char *name, const char *order) {
    bench_group row = {group_id, name, "null", "null", "''", "null", order, {"''", "''", "''", "''"}, NULL, NULL};
    return row;
}

void bench_groups_begin(const char *total) {
    list_begin(total);
}

void bench_groups_add(const bench_group *row) {
    separate();
    menu_bench_doc_put("{");
    first = true;
    field("SaleItemGroupID", row->group_id);
    field("SaleItemGroupName", row->name);
    field("SaleItemGroupStandID", row->stand);
    field("StandName", row->stand_name);
    field("SaleItemGroupComment", row->comment);
    field("SaleItemGroupImage", row->image);
    field("SaleItemGroupOrder", row->order);
    for (uint32_t index = 0; index < 4; index++) field(bulmar_keys[index], row->bulmar[index]);
    field("SaleItemGroupCreateUserID", "7");
    field("SaleItemGroupCreateDate", "'2025-03-14 19:05:00'");
    field(row->extra_key, row->extra_value);
    menu_bench_doc_put("}");
    first = false;
}

void bench_groups_element(const char *element) {
    separate();
    menu_bench_doc_put(element);
    first = false;
}

bench_parsed bench_groups_finish(const icash_arg *arg) {
    menu_bench_doc_put("]}}");
    return menu_bench_parse(ICASH_OP_GROUPS, arg, doc);
}

static void page_row(uint32_t pos_id, uint32_t groups) {
    char number[16], ids[96] = "'", names[160] = "'";
    bench_item row = bench_item_row(number);
    snprintf(number, sizeof number, "%u", (unsigned)pos_id);
    for (uint32_t index = 0; index < groups; index++) {
        char part[24];
        uint32_t group = (pos_id - 1u) * groups + index + 1u;
        snprintf(part, sizeof part, "%s%u", index == 0 ? "" : ",", (unsigned)group);
        strncat(ids, part, sizeof ids - strlen(ids) - 1u);
        snprintf(part, sizeof part, "%sG%u", index == 0 ? "" : ",", (unsigned)group);
        strncat(names, part, sizeof names - strlen(names) - 1u);
    }
    strncat(ids, "'", sizeof ids - strlen(ids) - 1u);
    strncat(names, "'", sizeof names - strlen(names) - 1u);
    row.groups = groups == 0 ? "null" : ids;
    row.names = groups == 0 ? "null" : names;
    bench_items_add(&row);
}

const char *bench_page(uint32_t rows, uint32_t groups) {
    char total[16];
    snprintf(total, sizeof total, "%u", (unsigned)rows);
    bench_items_begin(total);
    for (uint32_t index = 0; index < rows; index++) page_row(index + 1u, groups);
    menu_bench_doc_put("]}}");
    return doc;
}
