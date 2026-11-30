#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum {
    K_ID,
    K_STATUS,
    K_FORBID,
    K_PRICE,
    K_TAX,
    K_UNIT,
    K_INV,
    K_GROUP_IDS,
    K_GROUP_NAMES,
    K_NAME,
    K_COUNT
};

enum {
    REQUIRED = (1u << K_ID) | (1u << K_STATUS) | (1u << K_FORBID) | (1u << K_PRICE) | (1u << K_INV) | (1u << K_NAME)
};

typedef struct {
    char whole[POS_NAME_BYTES];
    char part[POS_ITEM_GROUPS][POS_NAME_BYTES];
    uint32_t n_parts;
    bool whole_cut;
    bool part_cut[POS_ITEM_GROUPS];
} item_names_t;

typedef struct {
    uint32_t pos_id;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[POS_ITEM_GROUPS];
    uint32_t n_ids;
    int64_t price_cents;
    uint32_t have;
    uint8_t status;
    uint8_t forbid;
    bool bad;
    bool pos_id_ok;
    bool name_ok;
    bool name_cut;
    bool inv_cut;
    char name[POS_NAME_BYTES];
    char inv[POS_INV_BYTES];
    item_names_t names;
} item_row_t;

typedef struct {
    item_row_t row;
    uint32_t prev;
    uint32_t largest;
    uint32_t put_groups[ICASH_GROUPS_PUT_CAP];
    uint32_t n_put_groups;
    bool unsorted;
} item_state_t;

static const char *const item_keys[K_COUNT] = {
    "SaleItemID", "SaleItemStatus", "SaleItemForbidSales", "SaleItemSellPrice", "SaleItemTaxGroupID",
    "SaleItemPrimaryMeasureUnitID", "SaleItemInventoryID", "SaleItemGroupID", "SaleItemGroupName", "SaleItemName",
};

static bool item_status(const icash_reader_t *reader, jpull_kind_t kind, uint8_t *status) {
    core_str_t text;
    if (!icash_value_string(reader, kind, &text)) return false;
    if (icash_text_is(text, "Normal")) *status = POS_STATUS_NORMAL;
    else if (icash_text_is(text, "Deleted")) *status = POS_STATUS_DELETED;
    else return false;
    return true;
}

static bool flag_value(const icash_reader_t *reader, jpull_kind_t kind, uint8_t *flag) {
    uint32_t value;
    if (kind == JP_NULL || !icash_value_u32(reader, kind, true, &value) || value > 1) return false;
    *flag = (uint8_t)value;
    return true;
}

static bool cut_string(const icash_reader_t *reader, jpull_kind_t kind, char *dst, size_t cap, bool *cut) {
    core_str_t text;
    return icash_value_string(reader, kind, &text) && icash_copy_cut(text, dst, cap, cut);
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

static bool group_list(core_str_t text, item_row_t *row) {
    core_str_t rest = text, part;
    uint32_t group;
    if (trim_spaces(text).len == 0) return true;
    while (icash_next_part(&rest, &part)) {
        if (!icash_digits_u32(trim_spaces(part), &group) || group == 0 || group > ICASH_GROUP_ID_MAX) return false;
        if (row->n_ids < POS_ITEM_GROUPS) row->groups[row->n_ids] = group;
        if (row->n_ids < UINT32_MAX) row->n_ids++;
    }
    return true;
}

static bool group_ids(const icash_reader_t *reader, jpull_kind_t kind, item_row_t *row) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    if (kind == JP_NUMBER) {
        row->n_ids = 1;
        return icash_value_u32(reader, kind, false, &row->groups[0]) && row->groups[0] <= ICASH_GROUP_ID_MAX;
    }
    return icash_value_string(reader, kind, &text) && group_list(text, row);
}

static void take_part(core_str_t part, item_names_t *names, uint32_t slot) {
    if (!icash_copy_cut(part, names->part[slot], POS_NAME_BYTES, &names->part_cut[slot])) names->part[slot][0] = 0;
}

static void group_names(const icash_reader_t *reader, jpull_kind_t kind, item_names_t *names) {
    core_str_t text, rest, part;
    if (!icash_value_string(reader, kind, &text)) return;
    if (!icash_copy_cut(text, names->whole, POS_NAME_BYTES, &names->whole_cut)) names->whole[0] = 0;
    rest = text;
    while (icash_next_part(&rest, &part)) {
        uint32_t slot = names->n_parts;
        if (slot < POS_ITEM_GROUPS) take_part(lead_trimmed(part), names, slot);
        if (names->n_parts < UINT32_MAX) names->n_parts++;
    }
}

static bool item_name(const icash_reader_t *reader, jpull_kind_t kind, item_row_t *row) {
    core_str_t text;
    if (!icash_value_string(reader, kind, &text)) return false;
    row->name_ok = icash_copy_cut(text, row->name, POS_NAME_BYTES, &row->name_cut);
    return true;
}

static bool item_id(const icash_reader_t *reader, jpull_kind_t kind, item_row_t *row) {
    row->pos_id_ok = icash_value_u32(reader, kind, false, &row->pos_id);
    return row->pos_id_ok;
}

static bool item_value(const icash_reader_t *reader, item_row_t *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case K_ID: return item_id(reader, kind, row);
    case K_STATUS: return item_status(reader, kind, &row->status);
    case K_FORBID: return flag_value(reader, kind, &row->forbid);
    case K_PRICE: return icash_value_cents(reader, kind, &row->price_cents);
    case K_TAX: return icash_value_u32(reader, kind, true, &row->tax_group);
    case K_UNIT: return icash_value_u32(reader, kind, true, &row->unit);
    case K_INV: return cut_string(reader, kind, row->inv, POS_INV_BYTES, &row->inv_cut);
    case K_GROUP_IDS: return group_ids(reader, kind, row);
    case K_GROUP_NAMES: group_names(reader, kind, &row->names); return true;
    default: return item_name(reader, kind, row);
    }
}

static icash_take_t item_field(icash_walk_t *walk, void *row_bytes, uint8_t key, jpull_kind_t kind) {
    item_row_t *row = row_bytes;
    if (item_value(&walk->reader, row, key, kind)) row->have |= 1u << key;
    else row->bad = true;
    return ICASH_TAKE_SKIP;
}

static const icash_fields_t item_fields = {item_keys, K_COUNT, item_field};

static bool group_put_before(item_state_t *state, uint32_t group) {
    uint32_t index;
    for (index = 0; index < state->n_put_groups; index++) {
        if (state->put_groups[index] == group) return true;
    }
    if (state->n_put_groups < ICASH_GROUPS_PUT_CAP) state->put_groups[state->n_put_groups++] = group;
    return false;
}

static bool group_name_of(const item_row_t *row, uint32_t index, const char **name, bool *cut) {
    if (row->n_ids == 1) {
        *name = row->names.whole;
        *cut = row->names.whole_cut;
    } else if (row->names.n_parts == row->n_ids) {
        *name = row->names.part[index];
        *cut = row->names.part_cut[index];
    } else {
        return false;
    }
    return (*name)[0] != 0;
}

static bool put_groups(icash_walk_t *walk, item_state_t *state, const item_row_t *row) {
    uint32_t index;
    for (index = 0; index < row->n_ids && index < POS_ITEM_GROUPS; index++) {
        pos_group_t group;
        const char *name;
        bool cut;
        if (!group_name_of(row, index, &name, &cut) || group_put_before(state, row->groups[index])) continue;
        memset(&group, 0, sizeof group);
        group.group = row->groups[index];
        group.flags = cut ? POS_FLAG_NAME_CUT : 0;
        memcpy(group.name, name, sizeof group.name);
        if (!icash_issue(walk, POS_PUT_GROUP, &group, sizeof group)) return false;
    }
    return true;
}

static bool put_item(icash_walk_t *walk, const item_row_t *row, uint32_t prev) {
    pos_put_item_t put;
    memset(&put, 0, sizeof put);
    put.pos_id = row->pos_id;
    put.prev_pos_id = prev;
    put.price_cents = icash_clamp_i32(row->price_cents);
    put.tax_group = row->tax_group;
    put.unit = row->unit;
    memcpy(put.groups, row->groups, sizeof put.groups);
    put.n_groups = (uint8_t)(row->n_ids < POS_ITEM_GROUPS ? row->n_ids : POS_ITEM_GROUPS);
    put.status = row->status;
    put.forbid = row->forbid;
    put.flags = (uint8_t)(row->inv_cut ? POS_FLAG_INV_CUT : 0);
    if (row->n_ids > POS_ITEM_GROUPS) put.flags |= POS_FLAG_GROUPS_CUT;
    memcpy(put.inv, row->inv, sizeof put.inv);
    return icash_issue(walk, POS_PUT_ITEM, &put, sizeof put);
}

static bool put_name(icash_walk_t *walk, const item_row_t *row) {
    pos_put_name_t put;
    if (!row->name_ok) {
        walk->done.skipped++;
        return true;
    }
    memset(&put, 0, sizeof put);
    put.pos_id = row->pos_id;
    put.flags = row->name_cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put.name, row->name, sizeof put.name);
    return icash_issue(walk, POS_PUT_ITEM_NAME, &put, sizeof put);
}

static uint32_t note_id(item_state_t *state, uint32_t pos_id) {
    uint32_t prev = state->prev;
    if (state->unsorted || pos_id <= prev) state->unsorted = true;
    state->prev = pos_id;
    if (pos_id > state->largest) state->largest = pos_id;
    return state->unsorted ? pos_id : prev;
}

static void item_end(icash_walk_t *walk, void *row_bytes, bool repeated) {
    const item_row_t *row = row_bytes;
    item_state_t *state = walk->pass;
    uint32_t prev = row->pos_id_ok ? note_id(state, row->pos_id) : 0;
    if (repeated || row->bad || (row->have & REQUIRED) != REQUIRED) {
        walk->done.skipped++;
        return;
    }
    if (!put_groups(walk, state, row) || !put_item(walk, row, prev)) return;
    walk->done.put++;
    if (!put_name(walk, row)) walk->failed = true;
}

static uint32_t pulled_count(const icash_walk_t *walk, const item_state_t *state) {
    uint32_t count = walk->arg.count + walk->done.put;
    if (state->unsorted) return 0;
    return count < walk->arg.count ? UINT32_MAX : count;
}

bool icash_parse_items(icash_walk_t *walk, const icash_survey_t *survey) {
    item_state_t *state = icash_walk_alloc(walk, sizeof *state);
    pos_pull_complete_t complete;
    icash_page_t page;
    if (state == NULL) return false;
    state->prev = walk->arg.prev_id;
    state->largest = walk->arg.prev_id;
    state->unsorted = (walk->arg.flags & ICASH_ARG_UNSORTED) != 0;
    walk->pass = state;
    if (!icash_walk_list(walk, &state->row, sizeof state->row, &item_fields, item_end)) return false;
    walk->done.last_id = state->prev;
    if (state->unsorted) walk->done.flags |= ICASH_DONE_UNSORTED;
    page = icash_list_page(walk, survey);
    if (page == ICASH_PAGE_EMPTY_EARLY) return false;
    if (page == ICASH_PAGE_MORE) return true;
    walk->done.flags |= ICASH_DONE_END;
    complete.last_pos_id = state->largest;
    complete.count = page == ICASH_PAGE_COMPLETE ? pulled_count(walk, state) : 0;
    return icash_issue(walk, POS_PULL_COMPLETE, &complete, sizeof complete);
}
