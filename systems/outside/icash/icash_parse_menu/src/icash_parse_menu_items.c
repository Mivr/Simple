#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum {
    KEY_ID,
    KEY_STATUS,
    KEY_FORBID,
    KEY_PRICE,
    KEY_TAX,
    KEY_UNIT,
    KEY_INV,
    KEY_GROUP_IDS,
    KEY_GROUP_NAMES,
    KEY_NAME,
    KEY_COUNT
};

enum {
    REQUIRED = (1u << KEY_ID) | (1u << KEY_STATUS) | (1u << KEY_FORBID) | (1u << KEY_PRICE) | (1u << KEY_INV) |
               (1u << KEY_NAME)
};

static const char *const item_keys[KEY_COUNT] = {
    "SaleItemID", "SaleItemStatus", "SaleItemForbidSales", "SaleItemSellPrice", "SaleItemTaxGroupID",
    "SaleItemPrimaryMeasureUnitID", "SaleItemInventoryID", "SaleItemGroupID", "SaleItemGroupName", "SaleItemName",
};

static bool item_status(const menu_reader *reader, jpull_kind_t kind, uint8_t *status) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    if (icash_parse_menu_text_is(text, "Normal")) *status = POS_STATUS_NORMAL;
    else if (icash_parse_menu_text_is(text, "Deleted")) *status = POS_STATUS_DELETED;
    else return false;
    return true;
}

static bool flag_value(const menu_reader *reader, jpull_kind_t kind, uint8_t *flag) {
    uint32_t value;
    if (kind == JP_NULL || !icash_parse_menu_value_u32(reader, kind, true, &value) || value > 1) return false;
    *flag = (uint8_t)value;
    return true;
}

static bool inv_value(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    return icash_parse_menu_copy_cut(text, row->inv, POS_INV_BYTES, &row->inv_cut);
}

static core_str_t lead_trimmed(core_str_t text) {
    while (text.len > 0 && text.ptr[0] == ' ') {
        text.ptr++;
        text.len--;
    }
    return text;
}

static core_str_t trim_spaces(core_str_t text) {
    text = lead_trimmed(text);
    while (text.len > 0 && text.ptr[text.len - 1u] == ' ') text.len--;
    return text;
}

static bool group_list(core_str_t text, menu_item_row *row) {
    core_str_t rest = text, part;
    uint32_t group;
    if (trim_spaces(text).len == 0) return true;
    while (icash_parse_menu_next_part(&rest, &part)) {
        if (!icash_parse_menu_digits(trim_spaces(part), &group) || group == 0) return false;
        if (group > ICASH_PARSE_MENU_GROUP_ID_MAX) return false;
        if (row->ids < POS_ITEM_GROUPS) row->groups[row->ids] = group;
        if (row->ids < UINT32_MAX) row->ids++;
    }
    return true;
}

static bool group_ids(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    if (kind == JP_NUMBER) {
        row->ids = 1;
        return icash_parse_menu_value_u32(reader, kind, false, &row->groups[0]) &&
               row->groups[0] <= ICASH_PARSE_MENU_GROUP_ID_MAX;
    }
    return icash_parse_menu_value_string(reader, kind, &text) && group_list(text, row);
}

static void take_part(core_str_t part, menu_item_names *names, uint32_t slot) {
    if (!icash_parse_menu_copy_cut(part, names->part[slot], POS_NAME_BYTES, &names->part_cut[slot])) {
        names->part[slot][0] = 0;
    }
}

static void group_names(const menu_reader *reader, jpull_kind_t kind, menu_item_names *names) {
    core_str_t text, rest, part;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return;
    if (!icash_parse_menu_copy_cut(text, names->whole, POS_NAME_BYTES, &names->whole_cut)) names->whole[0] = 0;
    rest = text;
    while (icash_parse_menu_next_part(&rest, &part)) {
        uint32_t slot = names->parts;
        if (slot < POS_ITEM_GROUPS) take_part(lead_trimmed(part), names, slot);
        if (names->parts < UINT32_MAX) names->parts++;
    }
}

static bool item_name(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    row->name_ok = icash_parse_menu_copy_cut(text, row->name, POS_NAME_BYTES, &row->name_cut);
    return true;
}

static bool item_id(const menu_reader *reader, jpull_kind_t kind, menu_item_row *row) {
    row->pos_id_ok = icash_parse_menu_value_u32(reader, kind, false, &row->pos_id);
    return row->pos_id_ok;
}

static bool text_value(const menu_reader *reader, menu_item_row *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case KEY_INV: return inv_value(reader, kind, row);
    case KEY_GROUP_IDS: return group_ids(reader, kind, row);
    case KEY_GROUP_NAMES: group_names(reader, kind, &row->names); return true;
    default: return item_name(reader, kind, row);
    }
}

static bool item_value(const menu_reader *reader, menu_item_row *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case KEY_ID: return item_id(reader, kind, row);
    case KEY_STATUS: return item_status(reader, kind, &row->status);
    case KEY_FORBID: return flag_value(reader, kind, &row->forbid);
    case KEY_PRICE: return icash_parse_menu_value_cents(reader, kind, &row->price_cents);
    case KEY_TAX: return icash_parse_menu_value_u32(reader, kind, true, &row->tax_group);
    case KEY_UNIT: return icash_parse_menu_value_u32(reader, kind, true, &row->unit);
    default: return text_value(reader, row, key, kind);
    }
}

static void item_field(menu_run *run, uint8_t key, jpull_kind_t kind) {
    if (item_value(&run->reader, &run->item, key, kind)) run->item.have |= 1u << key;
    else run->item.bad = true;
}

static bool group_put_before(menu_order *order, uint32_t group) {
    for (uint32_t index = 0; index < order->put_count; index++) {
        if (order->put_groups[index] == group) return true;
    }
    if (order->put_count < ICASH_PARSE_MENU_GROUPS_PUT_CAP) order->put_groups[order->put_count++] = group;
    return false;
}

static bool group_name_of(const menu_item_row *row, uint32_t index, const char **name, bool *cut) {
    if (row->ids == 1) {
        *name = row->names.whole;
        *cut = row->names.whole_cut;
    } else if (row->names.parts == row->ids) {
        *name = row->names.part[index];
        *cut = row->names.part_cut[index];
    } else {
        return false;
    }
    return (*name)[0] != 0;
}

static uint32_t new_groups(menu_order *order, const menu_item_row *row, uint32_t slots[POS_ITEM_GROUPS]) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < row->ids && index < POS_ITEM_GROUPS; index++) {
        const char *name;
        bool cut;
        if (!group_name_of(row, index, &name, &cut) || group_put_before(order, row->groups[index])) continue;
        slots[count++] = index;
    }
    return count;
}

static bool put_groups(menu_run *run, const uint32_t slots[POS_ITEM_GROUPS], uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        pos_group group;
        const char *name = "";
        bool cut = false;
        (void)group_name_of(&run->item, slots[index], &name, &cut);
        memset(&group, 0, sizeof group);
        group.group = run->item.groups[slots[index]];
        group.flags = cut ? POS_FLAG_NAME_CUT : 0;
        memcpy(group.name, name, sizeof group.name);
        if (!icash_parse_menu_issue(run, MENU_KIND_PUT_GROUP, &group)) return false;
    }
    return true;
}

static bool put_item(menu_run *run, uint32_t prev) {
    const menu_item_row *row = &run->item;
    pos_put_item put;
    memset(&put, 0, sizeof put);
    put.pos_id = row->pos_id;
    put.prev_pos_id = prev;
    put.price_cents = icash_parse_menu_clamp(row->price_cents);
    put.tax_group = row->tax_group;
    put.unit = row->unit;
    memcpy(put.groups, row->groups, sizeof put.groups);
    put.n_groups = (uint8_t)(row->ids < POS_ITEM_GROUPS ? row->ids : POS_ITEM_GROUPS);
    put.status = row->status;
    put.forbid = row->forbid;
    put.flags = (uint8_t)(row->inv_cut ? POS_FLAG_INV_CUT : 0);
    if (row->ids > POS_ITEM_GROUPS) put.flags |= POS_FLAG_GROUPS_CUT;
    memcpy(put.inv, row->inv, sizeof put.inv);
    return icash_parse_menu_issue(run, MENU_KIND_PUT_ITEM, &put);
}

static bool put_name(menu_run *run) {
    pos_put_name put;
    if (!run->item.name_ok) {
        run->done.skipped++;
        return true;
    }
    memset(&put, 0, sizeof put);
    put.pos_id = run->item.pos_id;
    put.flags = run->item.name_cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put.name, run->item.name, sizeof put.name);
    return icash_parse_menu_issue(run, MENU_KIND_PUT_ITEM_NAME, &put);
}

static bool item_valid(const menu_item_row *row, bool repeated) {
    return !repeated && !row->bad && (row->have & REQUIRED) == REQUIRED;
}

static uint8_t item_end(menu_run *run, bool repeated) {
    menu_mark mark = icash_parse_menu_mark(&run->order);
    uint32_t needs[MENU_KINDS] = {0};
    uint32_t slots[POS_ITEM_GROUPS] = {0};
    uint32_t prev = run->item.pos_id_ok ? icash_parse_menu_note_id(&run->order, run->item.pos_id) : 0;
    if (!item_valid(&run->item, repeated)) {
        run->done.skipped++;
        return MENU_ROW_GO_ON;
    }
    needs[MENU_KIND_PUT_GROUP] = new_groups(&run->order, &run->item, slots);
    needs[MENU_KIND_PUT_ITEM] = 1;
    needs[MENU_KIND_PUT_ITEM_NAME] = run->item.name_ok ? 1 : 0;
    if (!icash_parse_menu_room(run, needs)) {
        icash_parse_menu_back_to(&run->order, &mark);
        return MENU_ROW_STOP;
    }
    if (!put_groups(run, slots, needs[MENU_KIND_PUT_GROUP]) || !put_item(run, prev)) return MENU_ROW_FAIL;
    run->done.put++;
    return put_name(run) ? MENU_ROW_GO_ON : MENU_ROW_FAIL;
}

static const menu_fields item_fields = {item_keys, KEY_COUNT, false, item_field, item_end};

static uint8_t page_end(menu_run *run) {
    pos_pull_complete complete;
    uint8_t page = icash_parse_menu_page_of(run);
    if (page == MENU_PAGE_EMPTY_EARLY) return MENU_SLICE_MALFORMED;
    if (page == MENU_PAGE_MORE) return MENU_SLICE_DONE;
    run->done.flags |= ICASH_DONE_END;
    memset(&complete, 0, sizeof complete);
    complete.last_pos_id = run->order.largest;
    complete.count = page == MENU_PAGE_COMPLETE ? icash_parse_menu_listed_count(run) : 0;
    if (!icash_parse_menu_issue(run, MENU_KIND_PULL_COMPLETE, &complete)) return MENU_SLICE_MALFORMED;
    return MENU_SLICE_DONE;
}

uint8_t icash_parse_menu_items(menu_run *run) {
    run->order.prev = run->arg.prev_id;
    run->order.largest = run->arg.prev_id;
    run->order.unsorted = (run->arg.flags & ICASH_ARG_UNSORTED) != 0;
    if (!icash_parse_menu_walk_rows(run, &item_fields)) return MENU_SLICE_MALFORMED;
    run->done.last_id = run->order.prev;
    if (run->order.unsorted) run->done.flags |= ICASH_DONE_UNSORTED;
    return run->stopped ? MENU_SLICE_MORE : page_end(run);
}
