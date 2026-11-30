#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

enum { COLUMNS = 13, DEFAULT_ROWS = 10, MOST_ROWS = 1000, CREATE_USER = 5, ORDER_DIGITS = 10 };

typedef enum { COLUMN_ID = 0, COLUMN_NAME = 1, COLUMN_STAND = 2, COLUMN_STAND_NAME = 3, COLUMN_COMMENT = 4 } column_t;

enum { COLUMN_ORDER = 6 };

typedef struct {
    int column;
    bool descending;
    int64_t offset;
    int64_t count;
    int64_t only_id;
    const char *name_part;
} group_query_t;

static const char *const k_columns[COLUMNS] = {"SaleItemGroupID",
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
                                               "SaleItemGroupCreateDate"};

static const char k_sort_refusal[] =
    "sort must be in list: SaleItemGroupID, SaleItemGroupName, SaleItemGroupStandID, StandName, "
    "SaleItemGroupComment, SaleItemGroupImage, SaleItemGroupOrder, SaleItemGroupBulmarCreditSmetka, "
    "SaleItemGroupBulmarCreditSubSmetka, SaleItemGroupBulmarDebitSmetka, SaleItemGroupBulmarDebitSubSmetka, "
    "SaleItemGroupCreateUserID, SaleItemGroupCreateDate";

static void key(json_writer_t *writer, const char *name) { json_w_key(writer, core_str_from_cstr(name)); }

static void text_member(json_writer_t *writer, const char *name, const char *value) {
    key(writer, name);
    json_w_string(writer, core_str_from_cstr(value));
}

ij_group_t *ij_group_of(uint32_t ident) {
    for (size_t index = 0; index < ij_pos.n_groups; index++) {
        if (ij_pos.groups[index].ident == ident) return &ij_pos.groups[index];
    }
    return NULL;
}

ij_group_t *ij_group_new(const char *name, int32_t order) {
    ij_group_t *group;
    if (ij_pos.n_groups >= IJ_GROUPS_CAP || strlen(name) >= IJ_NAME_BYTES) return NULL;
    group = &ij_pos.groups[ij_pos.n_groups++];
    memset(group, 0, sizeof *group);
    group->ident = ij_pos.next_group_id++;
    group->order = order;
    memcpy(group->name, name, strlen(name));
    return group;
}

size_t ij_live_groups(void) {
    size_t count = 0;
    for (size_t index = 0; index < ij_pos.n_groups; index++) count += ij_pos.groups[index].removed ? 0u : 1u;
    return count;
}

static int column_of(const char *name) {
    for (int column = 0; column < COLUMNS; column++) {
        if (strcmp(name, k_columns[column]) == 0) return column;
    }
    return -1;
}

static const char *query_of(const ij_form_t *form, group_query_t *query) {
    const char *sort = ij_form_value(form, "sort"), *order = ij_form_value(form, "order");
    memset(query, 0, sizeof *query);
    query->count = DEFAULT_ROWS;
    query->column = sort == NULL ? COLUMN_ID : column_of(sort);
    if (query->column < 0) return k_sort_refusal;
    if (order != NULL && strcmp(order, "ASC") != 0 && strcmp(order, "DESC") != 0) return "order must be ASC or DESC";
    query->descending = order != NULL && strcmp(order, "DESC") == 0;
    if (ij_form_value(form, "offset") != NULL && !ij_form_number(form, "offset", &query->offset)) {
        return "Invalid parameters";
    }
    if (ij_form_value(form, "count") != NULL && !ij_form_number(form, "count", &query->count)) {
        return "Invalid parameters";
    }
    if (query->count < 1 || query->count > MOST_ROWS) return "Invalid parameters";
    if (ij_form_value(form, "SaleItemGroupID") != NULL && !ij_form_number(form, "SaleItemGroupID", &query->only_id)) {
        return "Invalid parameters";
    }
    query->name_part = ij_form_value(form, "SaleItemGroupName");
    return NULL;
}

static bool visible(const ij_group_t *group, const group_query_t *query) {
    if (group->removed) return false;
    if (query->only_id != 0 && group->ident != (uint64_t)query->only_id) return false;
    return query->name_part == NULL || strstr(group->name, query->name_part) != NULL;
}

static int by_column(const ij_group_t *left, const ij_group_t *right, int column) {
    if (column == COLUMN_NAME) return strcmp(left->name, right->name);
    if (column == COLUMN_COMMENT) return strcmp(left->comment, right->comment);
    if (column == COLUMN_ORDER) return (left->order > right->order) - (left->order < right->order);
    if (column == COLUMN_STAND || column == COLUMN_STAND_NAME) {
        return (left->stand > right->stand) - (left->stand < right->stand);
    }
    return 0;
}

static bool goes_before(const ij_group_t *left, const ij_group_t *right, const group_query_t *query) {
    int order = by_column(left, right, query->column);
    if (order == 0) order = (left->ident > right->ident) - (left->ident < right->ident);
    return query->descending ? order > 0 : order < 0;
}

static size_t sorted(const group_query_t *query, uint8_t rows[IJ_GROUPS_CAP]) {
    size_t total = 0;
    for (size_t index = 0; index < ij_pos.n_groups; index++) {
        size_t place;
        if (!visible(&ij_pos.groups[index], query)) continue;
        place = total++;
        while (place > 0 && goes_before(&ij_pos.groups[index], &ij_pos.groups[rows[place - 1u]], query)) {
            rows[place] = rows[place - 1u];
            place--;
        }
        rows[place] = (uint8_t)index;
    }
    return total;
}

static void write_stand(json_writer_t *writer, const ij_group_t *group) {
    key(writer, "SaleItemGroupStandID");
    if (group->stand == 0) json_w_null(writer);
    if (group->stand != 0) json_w_u64(writer, group->stand);
    key(writer, "StandName");
    if (group->stand == 0) json_w_null(writer);
    if (group->stand != 0) json_w_string(writer, core_str_from_cstr("Измислен щанд"));
}

static void write_group(json_writer_t *writer, const ij_group_t *group) {
    json_w_begin_object(writer);
    key(writer, "SaleItemGroupID");
    json_w_u64(writer, group->ident);
    text_member(writer, "SaleItemGroupName", group->name);
    write_stand(writer, group);
    text_member(writer, "SaleItemGroupComment", group->comment);
    key(writer, "SaleItemGroupImage");
    json_w_null(writer);
    key(writer, "SaleItemGroupOrder");
    json_w_i64(writer, group->order);
    for (int column = 7; column < 11; column++) text_member(writer, k_columns[column], "");
    key(writer, "SaleItemGroupCreateUserID");
    json_w_u64(writer, CREATE_USER);
    text_member(writer, "SaleItemGroupCreateDate", "2026-11-02 10:15:00");
    json_w_end_object(writer);
}

static bool list_fault(ij_fault_t fault) {
    if (ij_pos.fault != fault || ij_pos.fault_method != IJ_M_GROUPS || ij_pos.fault_times == 0) return false;
    ij_pos.fault_times--;
    return true;
}

static void write_rows(json_writer_t *writer, const group_query_t *query, const uint8_t *rows, size_t total,
                       int64_t most) {
    int64_t written = 0;
    key(writer, "Data");
    json_w_begin_array(writer);
    for (size_t index = (size_t)query->offset; index < total && written < most; index++, written++) {
        write_group(writer, &ij_pos.groups[rows[index]]);
    }
    json_w_end_array(writer);
}

const char *ij_serve_groups(const ij_form_t *form, core_buf_t *out) {
    group_query_t query;
    json_writer_t writer;
    uint8_t rows[IJ_GROUPS_CAP];
    const char *refusal = query_of(form, &query);
    bool short_page = list_fault(IJ_FAULT_SHORT), no_total = list_fault(IJ_FAULT_NO_TOTAL);
    size_t total;
    if (refusal != NULL) return refusal;
    total = sorted(&query, rows);
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    if (!no_total) {
        key(&writer, "TotalRecords");
        json_w_u64(&writer, total);
    }
    write_rows(&writer, &query, rows, total, short_page || no_total ? IJ_SHORT_ROWS : query.count);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer) ? NULL : "Internal error";
}

static bool signed_value(const ij_form_t *form, const char *name, int32_t *value) {
    const char *text = ij_form_value(form, name);
    int64_t magnitude = 0;
    size_t start = text != NULL && text[0] == '-' ? 1u : 0u;
    *value = 0;
    if (text == NULL) return true;
    if (text[start] == '\0' || (text[start] == '0' && (start == 1u || text[start + 1u] != '\0'))) return false;
    for (size_t pos = start; text[pos] != '\0'; pos++) {
        if (text[pos] < '0' || text[pos] > '9' || pos - start >= ORDER_DIGITS) return false;
        magnitude = magnitude * 10 + (text[pos] - '0');
    }
    if (magnitude > INT32_MAX) return false;
    *value = (int32_t)(start == 1u ? -magnitude : magnitude);
    return true;
}

static bool fill_text(char *dst, size_t cap, const char *value) {
    memset(dst, 0, cap);
    if (value == NULL) return true;
    if (strlen(value) >= cap) return false;
    memcpy(dst, value, strlen(value));
    return true;
}

static bool replace_every_field(const ij_form_t *form, ij_group_t *group) {
    int64_t stand = 0;
    if (!signed_value(form, "SaleItemGroupOrder", &group->order)) return false;
    if (!fill_text(group->name, sizeof group->name, ij_form_value(form, "SaleItemGroupName"))) return false;
    if (!fill_text(group->comment, sizeof group->comment, ij_form_value(form, "SaleItemGroupComment"))) return false;
    if (ij_form_value(form, "SaleItemGroupStandID") != NULL && !ij_form_number(form, "SaleItemGroupStandID", &stand)) {
        return false;
    }
    group->stand = (uint32_t)stand;
    return true;
}

static const char *answer_group(core_buf_t *out, uint32_t ident, const char *mode) {
    json_writer_t writer;
    ij_pos.writes++;
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    key(&writer, "SaleItemGroupID");
    json_w_u64(&writer, ident);
    text_member(&writer, "mode", mode);
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer) ? NULL : "Internal error";
}

static const char *create(const ij_form_t *form, core_buf_t *out) {
    ij_group_t made, *group;
    memset(&made, 0, sizeof made);
    if (ij_form_value(form, "SaleItemGroupName") == NULL || !replace_every_field(form, &made)) {
        return "Invalid parameters";
    }
    group = ij_group_new(made.name, made.order);
    if (group == NULL) return "Invalid parameters";
    memcpy(group->comment, made.comment, sizeof made.comment);
    group->stand = made.stand;
    return answer_group(out, group->ident, "created");
}

static bool creates_instead(void) {
    if (ij_pos.fault != IJ_FAULT_CREATES || ij_pos.fault_method != IJ_M_GROUP_ADD || ij_pos.fault_times == 0) {
        return false;
    }
    ij_pos.fault_times--;
    return true;
}

const char *ij_serve_group_add(const ij_form_t *form, core_buf_t *out) {
    int64_t ident = 0;
    ij_group_t *group, copy;
    if (ij_form_value(form, "EditSaleItemGroupID") == NULL || creates_instead()) return create(form, out);
    if (!ij_form_number(form, "EditSaleItemGroupID", &ident)) return "Invalid parameters";
    group = ij_group_of((uint32_t)ident);
    if (group == NULL || group->removed) return "Sale item group not found";
    copy = *group;
    if (!replace_every_field(form, &copy)) return "Invalid parameters";
    *group = copy;
    return answer_group(out, group->ident, "updated");
}

const char *ij_serve_group_trap(const ij_form_t *form, core_buf_t *out) {
    ij_pos.trap_calls++;
    return create(form, out);
}
