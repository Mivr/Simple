#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum {
    G_ID,
    G_NAME,
    G_STAND,
    G_STAND_NAME,
    G_COMMENT,
    G_IMAGE,
    G_ORDER,
    G_CREDIT,
    G_CREDIT_SUB,
    G_DEBIT,
    G_DEBIT_SUB,
    G_CREATE_USER,
    G_CREATE_DATE,
    G_COUNT
};

enum { REQUIRED = (1u << G_ID) | (1u << G_NAME) | (1u << G_STAND) | (1u << G_ORDER) };

static const uint32_t negative_limit = 2147483648u;

static const char *const group_keys[G_COUNT] = {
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

typedef struct {
    uint32_t group;
    uint32_t stand;
    int32_t order;
    uint32_t have;
    bool id_ok;
    bool bad;
    bool extras;
    bool name_cut;
    bool stand_cut;
    char name[POS_NAME_BYTES];
    char stand_name[POS_STAND_BYTES];
} group_row_t;

typedef struct {
    group_row_t row;
    uint32_t prev;
    uint32_t largest;
    bool unsorted;
} group_state_t;

static bool signed_i32(core_str_t text, int32_t *value) {
    core_str_t digits = text;
    uint32_t magnitude;
    bool negative = text.len > 0 && text.ptr[0] == '-';
    if (negative) {
        digits.ptr++;
        digits.len--;
    }
    if (!icash_digits_u32(digits, &magnitude)) return false;
    if (magnitude > (negative ? negative_limit : (uint32_t)INT32_MAX)) return false;
    *value = negative ? (int32_t)(-(int64_t)magnitude) : (int32_t)magnitude;
    return true;
}

static bool order_value(const icash_reader_t *reader, jpull_kind_t kind, int32_t *order) {
    *order = 0;
    if (kind == JP_NULL) return true;
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return false;
    return signed_i32(reader->tok.text, order);
}

static bool id_value(const icash_reader_t *reader, jpull_kind_t kind, bool zero_ok, uint32_t *id) {
    if (kind == JP_NULL && !zero_ok) return false;
    return icash_value_u32(reader, kind, zero_ok, id) && *id <= ICASH_GROUP_ID_MAX;
}

static bool text_value(const icash_reader_t *reader, jpull_kind_t kind, char *dst, size_t cap, bool *cut) {
    core_str_t text;
    return icash_value_string(reader, kind, &text) && icash_copy_cut(text, dst, cap, cut);
}

static bool stand_name_value(const icash_reader_t *reader, jpull_kind_t kind, group_row_t *row) {
    if (kind == JP_NULL) return true;
    return text_value(reader, kind, row->stand_name, POS_STAND_BYTES, &row->stand_cut);
}

static bool group_id_value(const icash_reader_t *reader, jpull_kind_t kind, group_row_t *row) {
    row->id_ok = id_value(reader, kind, false, &row->group);
    return row->id_ok;
}

static bool empty_string(const icash_reader_t *reader, jpull_kind_t kind) {
    return kind == JP_STRING && !reader->tok.overlong && reader->tok.text.len == 0;
}

static bool blank(const icash_reader_t *reader, jpull_kind_t kind) {
    return kind == JP_NULL || empty_string(reader, kind);
}

static bool harmless(const icash_reader_t *reader, jpull_kind_t kind) {
    bool scalar = (kind == JP_NUMBER || kind == JP_STRING) && !reader->tok.overlong;
    return blank(reader, kind) || (scalar && icash_text_is(reader->tok.text, "0"));
}

static bool group_value(const icash_reader_t *reader, group_row_t *row, uint8_t key, jpull_kind_t kind) {
    switch (key) {
    case G_ID: return group_id_value(reader, kind, row);
    case G_NAME: return text_value(reader, kind, row->name, POS_NAME_BYTES, &row->name_cut);
    case G_STAND: return id_value(reader, kind, true, &row->stand);
    case G_STAND_NAME: return stand_name_value(reader, kind, row);
    case G_ORDER: return order_value(reader, kind, &row->order);
    case G_CREATE_USER:
    case G_CREATE_DATE: return true;
    default:
        if (!blank(reader, kind)) row->extras = true;
        return true;
    }
}

static icash_take_t group_field(icash_walk_t *walk, void *row_bytes, uint8_t key, jpull_kind_t kind) {
    group_row_t *row = row_bytes;
    if (key >= G_COUNT) {
        if (!harmless(&walk->reader, kind)) row->extras = true;
        return ICASH_TAKE_SKIP;
    }
    if (group_value(&walk->reader, row, key, kind)) row->have |= 1u << key;
    else row->bad = true;
    return ICASH_TAKE_SKIP;
}

static const icash_fields_t group_fields = {group_keys, G_COUNT, group_field};

static uint32_t note_id(group_state_t *state, uint32_t group) {
    uint32_t prev = state->prev;
    if (state->unsorted || group <= prev) state->unsorted = true;
    state->prev = group;
    if (group > state->largest) state->largest = group;
    return state->unsorted ? group : prev;
}

static bool row_valid(const group_row_t *row, bool repeated) {
    if (repeated || row->bad || (row->have & REQUIRED) != REQUIRED) return false;
    return row->stand != 0 || row->stand_name[0] == 0;
}

static bool put_name(icash_walk_t *walk, const group_row_t *row) {
    pos_group_t put;
    memset(&put, 0, sizeof put);
    put.group = row->group;
    put.flags = row->name_cut ? POS_FLAG_NAME_CUT : 0;
    memcpy(put.name, row->name, sizeof put.name);
    return icash_issue(walk, POS_PUT_CATEGORY_NAME, &put, sizeof put);
}

static bool put_category(icash_walk_t *walk, const group_row_t *row, uint32_t prev) {
    pos_put_category_t put;
    memset(&put, 0, sizeof put);
    put.group = row->group;
    put.prev_group = prev;
    put.order = row->order;
    put.stand = row->stand;
    if (row->extras || row->stand != 0) put.flags |= POS_CATEGORY_FLAG_EXTRAS;
    if (row->stand_cut) put.flags |= POS_CATEGORY_FLAG_STAND_CUT;
    memcpy(put.stand_name, row->stand_name, sizeof put.stand_name);
    return icash_issue(walk, POS_PUT_CATEGORY, &put, sizeof put);
}

static void group_end(icash_walk_t *walk, void *row_bytes, bool repeated) {
    const group_row_t *row = row_bytes;
    group_state_t *state = walk->pass;
    uint32_t prev = row->id_ok ? note_id(state, row->group) : 0;
    if (!row_valid(row, repeated)) {
        walk->done.skipped++;
        return;
    }
    if (!put_name(walk, row) || !put_category(walk, row, prev)) return;
    walk->done.put++;
}

static void start(group_state_t *state, const icash_arg_t *arg) {
    bool prev_ok = arg->prev_id <= ICASH_GROUP_ID_MAX;
    state->prev = prev_ok ? arg->prev_id : 0;
    state->largest = state->prev;
    state->unsorted = !prev_ok || (arg->flags & ICASH_ARG_UNSORTED) != 0;
}

static uint32_t listed_count(const icash_walk_t *walk, const group_state_t *state) {
    uint32_t count = walk->arg.count + walk->done.put;
    if (state->unsorted) return 0;
    return count < walk->arg.count ? UINT32_MAX : count;
}

bool icash_parse_groups(icash_walk_t *walk, const icash_survey_t *survey) {
    group_state_t *state = icash_walk_alloc(walk, sizeof *state);
    pos_categories_complete_t complete;
    icash_page_t page;
    if (state == NULL) return false;
    start(state, &walk->arg);
    walk->pass = state;
    if (!icash_walk_list_all(walk, &state->row, sizeof state->row, &group_fields, group_end)) return false;
    walk->done.last_id = state->prev;
    if (state->unsorted) walk->done.flags |= ICASH_DONE_UNSORTED;
    page = icash_list_page(walk, survey);
    if (page == ICASH_PAGE_EMPTY_EARLY) return false;
    if (page == ICASH_PAGE_MORE) return true;
    walk->done.flags |= ICASH_DONE_END;
    complete.last_group = state->largest;
    complete.count = page == ICASH_PAGE_COMPLETE ? listed_count(walk, state) : 0;
    return icash_issue(walk, POS_CATEGORIES_COMPLETE, &complete, sizeof complete);
}
