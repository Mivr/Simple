#include "lib/mod/endpoints/tests/endpoints_model.h"

#include <string.h>

#include "lib/view/declare/declare.h"

endpoints_model model_table;
char model_pool[MODEL_POOL_BYTES];

typedef struct model_case {
    const bench_record *record;
    declare_view view;
    model_row *target;
    bool retired;
    bool fresh;
} model_case;

void endpoints_model_reset(call_address own) {
    memset(&model_table, 0, sizeof model_table);
    model_table.own = own;
}

uint16_t model_cap(uint8_t row_kind) {
    static const uint16_t caps[6] = {0, ENDPOINTS_TOOLS_MAX, ENDPOINTS_FAMILIES_MAX, ENDPOINTS_ACTIONS_MAX, 1,
                                     ENDPOINTS_ROWS_MAX};
    return row_kind < 6 ? caps[row_kind] : 0;
}

uint8_t endpoints_model_count(uint8_t row_kind) {
    static const uint8_t counts[6] = {0, 4, 3, 4, 5, 0};
    return row_kind < 6 ? counts[row_kind] : 0;
}

model_row *model_slot(uint8_t row_kind, uint16_t slot) {
    if (slot >= model_cap(row_kind)) return NULL;
    if (row_kind == DECLARE_TOOL) return &model_table.tools[slot];
    if (row_kind == DECLARE_FAMILY) return &model_table.families[slot];
    if (row_kind == DECLARE_ACTION) return &model_table.actions[slot];
    if (row_kind == DECLARE_SERVER) return &model_table.server;
    return &model_table.endpoints[slot];
}

core_str_t model_text_of(model_text text) {
    return (core_str_t){text.bytes == 0 ? NULL : model_pool + text.offset, text.bytes};
}

uint32_t endpoints_model_run(const model_row *row) {
    uint32_t total = 0;
    for (int index = 0; index < MODEL_TEXTS; index++) total += row->texts[index].bytes;
    return total;
}

uint32_t model_list_share(uint8_t row_kind, const model_row *row) {
    if (row_kind == DECLARE_TOOL) return row->texts[3].bytes;
    return row_kind == DECLARE_FAMILY || row_kind == DECLARE_ACTION ? endpoints_model_run(row) : 0;
}

static uint64_t model_sum(bool list_only) {
    uint64_t total = 0;
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_SERVER; row_kind++) {
        for (uint16_t slot = 0; slot < model_cap(row_kind); slot++) {
            const model_row *row = model_slot(row_kind, slot);
            if (row->accepted) total += list_only ? model_list_share(row_kind, row) : endpoints_model_run(row);
        }
    }
    return total;
}

static bool in_range(const declare_row *row) {
    bool address = row->address.system >= 1 && row->address.system <= 16 && row->address.slot >= 1 &&
                   row->address.slot <= 5;
    return address && row->row_kind >= 1 && row->row_kind <= 5 && row->row <= 191;
}

static bool path_fine(core_str_t path) {
    if (path.len < 1 || path.len > 64 || path.ptr[0] != '/') return false;
    for (size_t index = 0; index < path.len; index++) {
        unsigned char byte = (unsigned char)path.ptr[index];
        if (byte <= ' ' || byte > '~' || byte == '?' || byte == '#' || byte == '%') return false;
    }
    return true;
}

static bool view_fine(const model_case *current) {
    const declare_view *view = &current->view;
    uint8_t row_kind = current->record->row.row_kind;
    if (row_kind == DECLARE_ENDPOINT) return path_fine(view->texts[0]) && view->verbs != 0 && view->verbs < 128 && view->serve == 1;
    if (row_kind == DECLARE_ACTION && !current->retired) return view->texts[0].len > 0 && view->texts[3].len > 0;
    return true;
}

static model_row *find_tool(const declare_row *row, bool *fresh) {
    for (uint16_t slot = 0; slot < model_table.tool_count; slot++) {
        model_row *tool = &model_table.tools[slot];
        if (tool->address.system == row->address.system && tool->address.slot == row->address.slot && tool->row == row->row)
            return tool;
    }
    *fresh = true;
    return model_table.tool_count < ENDPOINTS_TOOLS_MAX ? &model_table.tools[model_table.tool_count] : NULL;
}

static void find_target(model_case *current) {
    const declare_row *row = &current->record->row;
    current->fresh = false;
    if (row->row_kind == DECLARE_TOOL) {
        current->target = find_tool(row, &current->fresh);
        return;
    }
    current->target = model_slot(row->row_kind, row->row_kind == DECLARE_SERVER ? 0 : row->row);
    current->fresh = current->target != NULL && !current->target->accepted;
}

static bool same_texts(const model_row *other, const declare_view *view, int first, int second) {
    return core_str_eq(model_text_of(other->texts[first]), view->texts[first]) &&
           core_str_eq(model_text_of(other->texts[second]), view->texts[second]);
}

static bool endpoint_path_taken(const model_case *current) {
    for (int slot = 0; slot < ENDPOINTS_ROWS_MAX; slot++) {
        const model_row *other = &model_table.endpoints[slot];
        if (other != current->target && other->accepted && same_texts(other, &current->view, 0, 0)) return true;
    }
    return false;
}

static bool taken_in(const model_case *current, int first, int second) {
    uint8_t row_kind = current->record->row.row_kind;
    uint16_t count = row_kind == DECLARE_TOOL ? model_table.tool_count : model_cap(row_kind);
    for (uint16_t slot = 0; slot < count; slot++) {
        const model_row *other = model_slot(row_kind, slot);
        if (other != current->target && other->accepted && same_texts(other, &current->view, first, second)) return true;
    }
    return false;
}

static bool name_taken(const model_case *current) {
    uint8_t row_kind = current->record->row.row_kind;
    if (row_kind == DECLARE_ENDPOINT) return endpoint_path_taken(current);
    if (current->retired || row_kind == DECLARE_SERVER) return false;
    if (row_kind == DECLARE_ACTION) return taken_in(current, 1, 0) || taken_in(current, 3, 3);
    return taken_in(current, 0, 0);
}

static uint32_t view_run(const model_case *current, bool list_only) {
    uint8_t row_kind = current->record->row.row_kind;
    uint32_t total = 0;
    if (current->retired || (row_kind == DECLARE_SERVER && list_only)) return 0;
    if (row_kind == DECLARE_TOOL && list_only) return (uint32_t)current->view.texts[3].len;
    for (int index = 0; index < endpoints_model_count(row_kind); index++) total += (uint32_t)current->view.texts[index].len;
    return total;
}

static bool room_left(const model_case *current) {
    uint8_t row_kind = current->record->row.row_kind;
    uint64_t text_after = model_sum(false) + view_run(current, false);
    uint64_t list_after = model_sum(true) + view_run(current, true);
    if (current->target == NULL) return false;
    if (row_kind == DECLARE_ENDPOINT) return true;
    if (current->target->accepted) {
        text_after -= endpoints_model_run(current->target);
        list_after -= model_list_share(row_kind, current->target);
    }
    return text_after <= ENDPOINTS_TEXT_MAX && list_after <= ENDPOINTS_LIST_MAX;
}

static bool pool_put(model_text *text, core_str_t value) {
    *text = (model_text){0, 0};
    if (value.len == 0) return true;
    if (value.len > MODEL_POOL_BYTES - model_table.pool_used) return false;
    memcpy(model_pool + model_table.pool_used, value.ptr, value.len);
    *text = (model_text){model_table.pool_used, (uint32_t)value.len};
    model_table.pool_used += (uint32_t)value.len;
    return true;
}

static void store(model_case *current) {
    model_row *row = current->target;
    const declare_row *head = &current->record->row;
    uint8_t count = head->row_kind == DECLARE_ENDPOINT ? 1 : endpoints_model_count(head->row_kind);
    memset(row->texts, 0, sizeof row->texts);
    for (int index = 0; index < count && !current->retired; index++) (void)pool_put(&row->texts[index], current->view.texts[index]);
    row->stamp = ++model_table.stamp;
    row->address = head->address;
    row->row = head->row;
    row->order = current->view.order;
    memcpy(row->hash, head->hash, DECLARE_HASH_BYTES);
    row->accepted = 1;
    row->annotations = current->view.annotations;
    row->has_directory = current->view.has_directory;
    row->verbs = current->view.verbs;
    row->serve = current->view.serve;
    if (head->row_kind == DECLARE_TOOL && current->fresh) model_table.tool_count++;
    if (model_table.generation < UINT32_MAX) model_table.generation++;
}

static uint8_t judge_table(model_case *current) {
    find_target(current);
    if (current->target != NULL && current->target->accepted &&
        memcmp(current->target->hash, current->record->row.hash, DECLARE_HASH_BYTES) == 0)
        return ENDPOINTS_ACCEPTED;
    if (name_taken(current)) return ENDPOINTS_NAME_TAKEN;
    if (!room_left(current)) return ENDPOINTS_FULL;
    store(current);
    return ENDPOINTS_ACCEPTED;
}

static bool front_kind_elsewhere(const declare_row *row) {
    bool own = row->address.system == model_table.own.system && row->address.slot == model_table.own.slot;
    return row->row_kind != DECLARE_TOOL && !own;
}

static uint8_t judge(model_case *current, uint32_t tail_bytes) {
    const declare_row *row = &current->record->row;
    unsigned char hash[DECLARE_HASH_BYTES];
    if (row->wire_bytes > tail_bytes) return ENDPOINTS_MALFORMED;
    declare_wire_hash(current->record->wire, row->wire_bytes, hash);
    if (memcmp(hash, row->hash, sizeof hash) != 0) return ENDPOINTS_MALFORMED;
    if (front_kind_elsewhere(row)) return ENDPOINTS_NOT_FRONT;
    if (row->row_kind == DECLARE_SERVER && row->row != 0) return ENDPOINTS_SECOND_SERVER;
    if (!declare_wire_read(current->record->wire, row->wire_bytes, row->row_kind, &current->view)) return ENDPOINTS_MALFORMED;
    current->retired = row->row_kind != DECLARE_ENDPOINT && current->view.texts[row->row_kind == DECLARE_ACTION ? 1 : 0].len == 0;
    if (!view_fine(current)) return ENDPOINTS_MALFORMED;
    return judge_table(current);
}

uint8_t model_take(const bench_record *record, uint32_t tail_bytes, bool *answered) {
    model_case current;
    memset(&current, 0, sizeof current);
    current.record = record;
    *answered = in_range(&record->row);
    if (!*answered || record->row.wire_bytes > tail_bytes) {
        if (model_table.ignored < UINT16_MAX) model_table.ignored++;
        return ENDPOINTS_MALFORMED;
    }
    return judge(&current, tail_bytes);
}
