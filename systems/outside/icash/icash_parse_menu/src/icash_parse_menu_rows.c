#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

static const char *const data_key[] = {"data"};

static const char *const list_key[] = {"Data"};

static const uint32_t most_of_kind[MENU_KINDS] = {
    ICASH_PARSE_MENU_EMITS_MAX, ICASH_PARSE_MENU_EMITS_MAX, ICASH_PARSE_MENU_EMITS_MAX, 1,
    ICASH_PARSE_MENU_EMITS_MAX, ICASH_PARSE_MENU_EMITS_MAX, 1,
};

static bool to_key(menu_reader *reader, const char *const *key, jpull_kind_t *kind) {
    for (;;) {
        jpull_kind_t found_kind = icash_parse_menu_reader_next(reader);
        bool found;
        if (found_kind != JP_KEY) return false;
        found = icash_parse_menu_key_index(&reader->token, key, 1) == 0;
        *kind = icash_parse_menu_reader_next(reader);
        if (found) return true;
        if (!icash_parse_menu_reader_skip(reader, *kind)) return false;
    }
}

static bool to_list(menu_reader *reader) {
    jpull_kind_t kind;
    if (icash_parse_menu_reader_next(reader) != JP_BEGIN_OBJ) return false;
    if (!to_key(reader, data_key, &kind) || kind != JP_BEGIN_OBJ) return false;
    return to_key(reader, list_key, &kind) && kind == JP_BEGIN_ARR;
}

static void mark_key(uint32_t *seen, uint8_t key, uint8_t count, bool *repeated) {
    if (key >= count) return;
    if ((*seen & (1u << key)) != 0) *repeated = true;
    *seen |= 1u << key;
}

static bool walk_members(menu_run *run, const menu_fields *fields, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_parse_menu_reader_next(&run->reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_parse_menu_key_index(&run->reader.token, fields->keys, fields->count);
        mark_key(&seen, key, fields->count, repeated);
        kind = icash_parse_menu_reader_next(&run->reader);
        if (key < fields->count || fields->all_keys) fields->field(run, key, kind);
        if (!icash_parse_menu_reader_skip(&run->reader, kind)) return false;
    }
}

static void count_row(menu_run *run) {
    if (run->done.rows < UINT32_MAX) run->done.rows++;
}

static uint8_t object_row(menu_run *run, const menu_fields *fields) {
    bool repeated = false;
    uint8_t ended;
    memset(&run->item, 0, sizeof run->item);
    memset(&run->group, 0, sizeof run->group);
    if (!walk_members(run, fields, &repeated)) return MENU_ROW_FAIL;
    ended = fields->row_end(run, repeated);
    if (ended == MENU_ROW_GO_ON) count_row(run);
    return ended;
}

static uint8_t element(menu_run *run, jpull_kind_t kind, const menu_fields *fields) {
    uint64_t offset = run->reader.token.offset;
    if (offset > ICASH_WALK_BYTES_MAX) return MENU_ROW_FAIL;
    if (run->from_row > 0 && run->done.rows == run->from_row && offset != run->from_offset) return MENU_ROW_FAIL;
    run->row_offset = (uint32_t)offset;
    if (kind == JP_BEGIN_OBJ) return object_row(run, fields);
    if (!icash_parse_menu_reader_skip(&run->reader, kind)) return MENU_ROW_FAIL;
    run->done.skipped++;
    count_row(run);
    return MENU_ROW_GO_ON;
}

bool icash_parse_menu_walk_rows(menu_run *run, const menu_fields *fields) {
    if (!to_list(&run->reader)) return false;
    for (;;) {
        jpull_kind_t kind = icash_parse_menu_reader_next(&run->reader);
        uint8_t ended;
        if (kind == JP_END_ARR) return run->done.rows >= run->from_row;
        if (kind == JP_ERROR || kind == JP_END) return false;
        ended = element(run, kind, fields);
        if (ended == MENU_ROW_FAIL) return false;
        if (ended == MENU_ROW_STOP) {
            run->stopped = true;
            run->next_offset = run->row_offset;
            return true;
        }
    }
}

bool icash_parse_menu_emitting(const menu_run *run) {
    return run->done.rows >= run->from_row;
}

bool icash_parse_menu_room(const menu_run *run, const uint32_t needs[MENU_KINDS]) {
    if (!icash_parse_menu_emitting(run)) return true;
    for (uint8_t which = 0; which < MENU_KINDS; which++) {
        if (needs[which] > most_of_kind[which] - run->emitted[which]) return false;
    }
    return true;
}

static bool emit_kind(ev_out *out, uint8_t which, const void *record) {
    switch (which) {
    case MENU_KIND_PUT_GROUP: return icash_parse_menu_emit_put_group(out, record);
    case MENU_KIND_PUT_ITEM: return icash_parse_menu_emit_put_item(out, record);
    case MENU_KIND_PUT_ITEM_NAME: return icash_parse_menu_emit_put_item_name(out, record);
    case MENU_KIND_PULL_COMPLETE: return icash_parse_menu_emit_pull_complete(out, record);
    case MENU_KIND_PUT_CATEGORY_NAME: return icash_parse_menu_emit_put_category_name(out, record);
    case MENU_KIND_PUT_CATEGORY: return icash_parse_menu_emit_put_category(out, record);
    default: return icash_parse_menu_emit_categories_complete(out, record);
    }
}

bool icash_parse_menu_issue(menu_run *run, uint8_t which, const void *record) {
    if (run->failed || which >= MENU_KINDS) return false;
    if (run->commands < UINT32_MAX) run->commands++;
    if (!icash_parse_menu_emitting(run)) return true;
    if (run->emitted[which] >= most_of_kind[which] || !emit_kind(run->out, which, record)) {
        run->failed = true;
        return false;
    }
    run->emitted[which]++;
    return true;
}

uint32_t icash_parse_menu_note_id(menu_order *order, uint32_t number) {
    uint32_t prev = order->prev;
    if (order->unsorted || number <= prev) order->unsorted = true;
    order->prev = number;
    if (number > order->largest) order->largest = number;
    return order->unsorted ? number : prev;
}

menu_mark icash_parse_menu_mark(const menu_order *order) {
    menu_mark mark = {order->prev, order->largest, order->put_count, order->unsorted};
    return mark;
}

void icash_parse_menu_back_to(menu_order *order, const menu_mark *mark) {
    order->prev = mark->prev;
    order->largest = mark->largest;
    order->put_count = mark->put_count;
    order->unsorted = mark->unsorted;
}

uint8_t icash_parse_menu_page_of(const menu_run *run) {
    uint64_t seen = (uint64_t)run->arg.offset + run->done.rows;
    if (!run->survey.total_ok) {
        return run->done.rows < ICASH_PARSE_MENU_PAGE_ROWS ? MENU_PAGE_END_UNKNOWN : MENU_PAGE_MORE;
    }
    if (seen == run->survey.total) return MENU_PAGE_COMPLETE;
    if (seen > run->survey.total) return MENU_PAGE_END_UNKNOWN;
    return run->done.rows == 0 ? MENU_PAGE_EMPTY_EARLY : MENU_PAGE_MORE;
}

uint32_t icash_parse_menu_listed_count(const menu_run *run) {
    uint32_t count = run->arg.count + run->done.put;
    if (run->order.unsorted) return 0;
    return count < run->arg.count ? UINT32_MAX : count;
}
