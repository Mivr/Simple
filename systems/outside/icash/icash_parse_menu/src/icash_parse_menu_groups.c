#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum {
    GROUP_ID,
    GROUP_NAME,
    GROUP_STAND,
    GROUP_STAND_NAME,
    GROUP_COMMENT,
    GROUP_IMAGE,
    GROUP_ORDER,
    GROUP_CREDIT,
    GROUP_CREDIT_SUB,
    GROUP_DEBIT,
    GROUP_DEBIT_SUB,
    GROUP_CREATE_USER,
    GROUP_CREATE_DATE,
    GROUP_COUNT
};

enum { REQUIRED = (1u << GROUP_ID) | (1u << GROUP_NAME) | (1u << GROUP_STAND) | (1u << GROUP_ORDER) };

static const uint32_t negative_limit = 2147483648u;

static const char *const group_keys[GROUP_COUNT] = {
    "SaleItemGroupID",
    "SaleItemGroupName",
    "SaleItemGroupStandID",
    "StandName",
    "SaleItemGroupComment",
    "SaleItemGroupImage",
    "SaleItemGroupOrder",
    "SaleItemGroupBulmarCreditSmetka",
    "SaleItemGroupBulmarCreditSubSmetka",
    "SaleItemGroupBulmarDebitSmetka",
    "SaleItemGroupBulmarDebitSubSmetka",
    "SaleItemGroupCreateUserID",
    "SaleItemGroupCreateDate",
};

static bool signed_i32(core_str_t text, int32_t *value) {
    core_str_t digits = text;
    uint32_t magnitude;
    bool negative = text.len > 0 && text.ptr[0] == '-';
    if (negative) {
        digits.ptr++;
        digits.len--;
    }
    if (!icash_parse_menu_digits(digits, &magnitude)) return false;
    if (magnitude > (negative ? negative_limit : (uint32_t)INT32_MAX)) return false;
    *value = negative ? (int32_t)(-(int64_t)magnitude) : (int32_t)magnitude;
    return true;
}

static bool order_value(const menu_reader *reader, jpull_kind_t kind, int32_t *order) {
    *order = 0;
    if (kind == JP_NULL) return true;
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return false;
    return signed_i32(reader->token.text, order);
}

static bool id_value(const menu_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *number) {
    if (kind == JP_NULL && !zero_ok) return false;
    return icash_parse_menu_value_u32(reader, kind, zero_ok, number) && *number <= ICASH_PARSE_MENU_GROUP_ID_MAX;
}

static bool name_value(const menu_reader *reader, jpull_kind_t kind, menu_group_row *row) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    return icash_parse_menu_copy_cut(text, row->name, POS_NAME_BYTES, &row->name_cut);
}

static bool stand_name_value(const menu_reader *reader, jpull_kind_t kind, menu_group_row *row) {
    core_str_t text;
    if (kind == JP_NULL) return true;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return false;
    return icash_parse_menu_copy_cut(text, row->stand_name, POS_STAND_BYTES, &row->stand_cut);
}

static bool group_id_value(const menu_reader *reader, jpull_kind_t kind, menu_group_row *row) {
    row->id_ok = id_value(reader, kind, false, &row->group);
    return row->id_ok;
}

static bool harmless(const menu_reader *reader, jpull_kind_t kind) {
    return icash_parse_menu_value_blank(reader, kind) || icash_parse_menu_value_zero(reader, kind);
}

static bool group_value(const menu_reader *reader, menu_group_row *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case GROUP_ID: return group_id_value(reader, kind, row);
    case GROUP_NAME: return name_value(reader, kind, row);
    case GROUP_STAND: return id_value(reader, kind, true, &row->stand);
    case GROUP_STAND_NAME: return stand_name_value(reader, kind, row);
    case GROUP_ORDER: return order_value(reader, kind, &row->order);
    case GROUP_CREATE_USER:
    case GROUP_CREATE_DATE: return true;
    default:
        if (!icash_parse_menu_value_blank(reader, kind)) row->extras = true;
        return true;
    }
}

static void group_field(menu_run *run, uint8_t key, jpull_kind_t kind) {
    if (key >= GROUP_COUNT) {
        if (!harmless(&run->reader, kind)) run->group.extras = true;
        return;
    }
    if (group_value(&run->reader, &run->group, key, kind)) run->group.have |= 1u << key;
    else run->group.bad = true;
}

static bool row_valid(const menu_group_row *row, bool repeated) {
    if (repeated || row->bad || (row->have & REQUIRED) != REQUIRED) return false;
    return row->stand != 0 || row->stand_name[0] == 0;
}

static bool put_name(menu_run *run) {
    pos_group put;
    memset(&put, 0, sizeof put);
    put.group = run->group.group;
    put.flags = run->group.name_cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put.name, run->group.name, sizeof put.name);
    return icash_parse_menu_issue(run, MENU_KIND_PUT_CATEGORY_NAME, &put);
}

static bool put_category(menu_run *run, uint32_t prev) {
    const menu_group_row *row = &run->group;
    pos_put_category put;
    memset(&put, 0, sizeof put);
    put.group = row->group;
    put.prev_group = prev;
    put.order = row->order;
    put.stand = row->stand;
    if (row->extras || row->stand != 0) put.flags |= POS_CATEGORY_FLAG_EXTRAS;
    if (row->stand_cut) put.flags |= POS_CATEGORY_FLAG_STAND_CUT;
    memcpy(put.stand_name, row->stand_name, sizeof put.stand_name);
    return icash_parse_menu_issue(run, MENU_KIND_PUT_CATEGORY, &put);
}

static uint8_t group_end(menu_run *run, bool repeated) {
    menu_mark mark = icash_parse_menu_mark(&run->order);
    uint32_t needs[MENU_KINDS] = {0};
    uint32_t prev = run->group.id_ok ? icash_parse_menu_note_id(&run->order, run->group.group) : 0;
    if (!row_valid(&run->group, repeated)) {
        run->done.skipped++;
        return MENU_ROW_GO_ON;
    }
    needs[MENU_KIND_PUT_CATEGORY_NAME] = 1;
    needs[MENU_KIND_PUT_CATEGORY] = 1;
    if (!icash_parse_menu_room(run, needs)) {
        icash_parse_menu_back_to(&run->order, &mark);
        return MENU_ROW_STOP;
    }
    if (!put_name(run) || !put_category(run, prev)) return MENU_ROW_FAIL;
    run->done.put++;
    return MENU_ROW_GO_ON;
}

static const menu_fields group_fields = {group_keys, GROUP_COUNT, true, group_field, group_end};

static uint8_t page_end(menu_run *run) {
    pos_categories_complete complete;
    uint8_t page = icash_parse_menu_page_of(run);
    if (page == MENU_PAGE_EMPTY_EARLY) return MENU_SLICE_MALFORMED;
    if (page == MENU_PAGE_MORE) return MENU_SLICE_DONE;
    run->done.flags |= ICASH_DONE_END;
    memset(&complete, 0, sizeof complete);
    complete.last_group = run->order.largest;
    complete.count = page == MENU_PAGE_COMPLETE ? icash_parse_menu_listed_count(run) : 0;
    if (!icash_parse_menu_issue(run, MENU_KIND_CATEGORIES_COMPLETE, &complete)) return MENU_SLICE_MALFORMED;
    return MENU_SLICE_DONE;
}

uint8_t icash_parse_menu_groups(menu_run *run) {
    bool prev_ok = run->arg.prev_id <= ICASH_PARSE_MENU_GROUP_ID_MAX;
    run->order.prev = prev_ok ? run->arg.prev_id : 0;
    run->order.largest = run->order.prev;
    run->order.unsorted = !prev_ok || (run->arg.flags & ICASH_ARG_UNSORTED) != 0;
    if (!icash_parse_menu_walk_rows(run, &group_fields)) return MENU_SLICE_MALFORMED;
    run->done.last_id = run->order.prev;
    if (run->order.unsorted) run->done.flags |= ICASH_DONE_UNSORTED;
    return run->stopped ? MENU_SLICE_MORE : page_end(run);
}
