#include <string.h>

#include "systems/club/icash/icashwire/tests/icashfx.h"

static char g_doc[ICASHFX_JSON_BYTES];
static bool g_first;

static const char *const bulmar_keys[4] = {
    "SaleItemGroupBulmarCreditSmetka",
    "SaleItemGroupBulmarCreditSubSmetka",
    "SaleItemGroupBulmarDebitSmetka",
    "SaleItemGroupBulmarDebitSubSmetka",
};

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void field(const char *key, const char *value) {
    if (key == NULL || value == NULL) return;
    put(g_first ? "'" : ",'");
    g_first = false;
    put(key);
    put("':");
    put(value);
}

icashfx_group_row_t icashfx_group_row(const char *id, const char *name, const char *order) {
    icashfx_group_row_t row = {id, name, "null", "null", "''", "null", order, {"''", "''", "''", "''"}, NULL, NULL};
    return row;
}

void icashfx_groups_begin(const char *total) {
    g_doc[0] = 0;
    put("{'nonce':'1764964800','status':1,'data':{");
    if (total != NULL) {
        put("'TotalRecords':");
        put(total);
        put(",");
    }
    put("'Data':[");
    g_first = true;
}

static void separate(void) {
    if (!g_first) put(",");
}

void icashfx_groups_add(const icashfx_group_row_t *row) {
    size_t index;
    separate();
    put("{");
    g_first = true;
    field("SaleItemGroupID", row->id);
    field("SaleItemGroupName", row->name);
    field("SaleItemGroupStandID", row->stand);
    field("StandName", row->stand_name);
    field("SaleItemGroupComment", row->comment);
    field("SaleItemGroupImage", row->image);
    field("SaleItemGroupOrder", row->order);
    for (index = 0; index < 4; index++) field(bulmar_keys[index], row->bulmar[index]);
    field("SaleItemGroupCreateUserID", "2");
    field("SaleItemGroupCreateDate", "'2026-11-30 08:27:00'");
    field(row->extra_key, row->extra_value);
    put("}");
    g_first = false;
}

void icashfx_groups_element(const char *element) {
    separate();
    put(element);
    g_first = false;
}

icashfx_parsed_t icashfx_groups_finish(icash_session_t *session, const icash_arg_t *arg) {
    put("]}}");
    return icashfx_parse(session, ICASH_OP_GROUPS, arg, g_doc);
}

pos_put_category_t icashfx_put_category(uint32_t group, uint32_t prev_group, int32_t order, uint8_t flags) {
    pos_put_category_t put_category;
    memset(&put_category, 0, sizeof put_category);
    put_category.group = group;
    put_category.prev_group = prev_group;
    put_category.order = order;
    put_category.flags = flags;
    return put_category;
}

bool icashfx_listed_at(size_t index, const pos_group_t *name, const pos_put_category_t *put_category) {
    return icashfx_command_is(index, POS_PUT_CATEGORY_NAME, name, sizeof *name) &&
           icashfx_command_is(index + 1u, POS_PUT_CATEGORY, put_category, sizeof *put_category);
}
