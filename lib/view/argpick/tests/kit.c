#include "lib/view/argpick/tests/kit.h"

#include <string.h>

enum {
    KIT_ARENA_BYTES = 262144,
    KIT_TEXT_BYTES = 4096,
    KIT_REPORT_BYTES = 4096,
    KIT_SHOWN_BYTES = 4096,
    KIT_LONG_BYTES = 200000,
    KIT_UNTOUCHED = 0xEE,
    KIT_WALK_MOST = 100000
};

static const uint64_t kit_sentinel = 0xABCDEF;

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_report_storage[KIT_REPORT_BYTES];
static char kit_shown_storage[KIT_SHOWN_BYTES];
static char kit_long_storage[KIT_LONG_BYTES];
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static core_buf_t kit_report;
static core_buf_t kit_shown_buffer;
static args_reader kit_reader_state;

args_reader *argpick_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader_state, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader_state;
}

args_reader *kit_open_full(const char *json) {
    args_reader *reader = argpick_kit_open(json);
    size_t room = core_arena_capacity(&kit_arena) - core_arena_used(&kit_arena);
    if (reader == NULL || (room > 0 && core_arena_alloc(&kit_arena, room, 1) == NULL)) return NULL;
    return reader;
}

const char *argpick_kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

static void kit_put(const char *literal) {
    core_buf_put_str(&kit_shown_buffer, core_str_from_cstr(literal));
}

static void kit_put_hex(core_str_t bytes) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < bytes.len; index++) {
        core_buf_put_char(&kit_shown_buffer, digits[(unsigned char)bytes.ptr[index] >> 4]);
        core_buf_put_char(&kit_shown_buffer, digits[(unsigned char)bytes.ptr[index] & 0x0F]);
    }
}

static void kit_show_name(const args_ref *ref) {
    kit_put("name=");
    core_buf_put_str(&kit_shown_buffer, ref->name);
    if (ref->number == 0) return;
    kit_put("#");
    core_buf_put_u64(&kit_shown_buffer, ref->number);
}

static void kit_show_ref(const args_ref *ref) {
    if (ref->number == kit_sentinel && ref->by_name == KIT_UNTOUCHED) {
        kit_put("untouched");
        return;
    }
    if (ref->by_name == 1) {
        kit_show_name(ref);
        return;
    }
    if (ref->name.len > 0) {
        kit_put("id=");
        kit_put_hex(ref->name);
        return;
    }
    kit_put("number=");
    core_buf_put_u64(&kit_shown_buffer, ref->number);
}

static void kit_show_signed(int64_t number) {
    if (number < 0) kit_put("-");
    core_buf_put_u64(&kit_shown_buffer, number < 0 ? (uint64_t)0 - (uint64_t)number : (uint64_t)number);
}

static void kit_show_map(const argpick_map *map) {
    if (map->used == kit_sentinel) {
        kit_put("untouched");
        return;
    }
    for (uint32_t index = 0; index < map->used; index++) {
        const argpick_pair *pair = &map->pairs[index];
        if (index > 0) kit_put(";");
        core_buf_put_str(&kit_shown_buffer, pair->key);
        kit_put("@");
        core_buf_put_u64(&kit_shown_buffer, pair->index);
        if (pair->number != 0) kit_put("#");
        if (pair->number != 0) core_buf_put_u64(&kit_shown_buffer, pair->number);
        kit_put("=");
        kit_show_signed(pair->amount);
    }
}

static void kit_show_numbers(uint32_t used, const uint32_t *ids, const uint8_t *chosen) {
    if (used == kit_sentinel) {
        kit_put("untouched");
        return;
    }
    for (uint32_t index = 0; index < used; index++) {
        if (index > 0) kit_put(",");
        core_buf_put_u64(&kit_shown_buffer, ids != NULL ? ids[index] : chosen[index]);
    }
}

static void kit_show_choice(const argpick_choice *choice) {
    if (choice->choice == KIT_UNTOUCHED) {
        kit_put("untouched");
        return;
    }
    core_buf_put_u64(&kit_shown_buffer, choice->choice);
}

static void kit_show(kit_kind kind, const void *value) {
    const argpick_ids *ids = value;
    const argpick_list *list = value;
    switch (kind) {
    case KIT_REF: kit_show_ref(value); break;
    case KIT_MAP: kit_show_map(value); break;
    case KIT_IDS: kit_show_numbers(ids->used, ids->ids, NULL); break;
    case KIT_LIST: kit_show_numbers(list->used, NULL, list->chosen); break;
    case KIT_CHOICE: kit_show_choice(value); break;
    default: core_buf_put_u64(&kit_shown_buffer, ((const argpick_walk *)value)->next); break;
    }
}

const char *argpick_kit_shown(kit_kind kind, args_rc result, const void *value) {
    if (!core_buf_init(&kit_shown_buffer, kit_shown_storage, sizeof kit_shown_storage)) return "kit: no room";
    (void)result;
    kit_show(kind, value);
    return core_buf_cstr(&kit_shown_buffer);
}

typedef union kit_value {
    args_ref ref;
    argpick_choice choice;
    argpick_map map;
    argpick_ids ids;
    argpick_list list;
    argpick_walk walk;
} kit_value;

static void kit_prepare(const kit_table *table, kit_value *value) {
    memset(value, 0, sizeof *value);
    switch (table->kind) {
    case KIT_REF: value->ref = (args_ref){.number = kit_sentinel, .by_name = KIT_UNTOUCHED}; break;
    case KIT_CHOICE:
        value->choice = *(const argpick_choice *)table->setup;
        value->choice.choice = KIT_UNTOUCHED;
        break;
    case KIT_MAP:
        value->map = *(const argpick_map *)table->setup;
        value->map.used = (uint32_t)kit_sentinel;
        break;
    case KIT_IDS:
        value->ids = *(const argpick_ids *)table->setup;
        value->ids.used = (uint32_t)kit_sentinel;
        break;
    case KIT_LIST:
        value->list = *(const argpick_list *)table->setup;
        value->list.used = (uint32_t)kit_sentinel;
        break;
    default: value->walk = *(const argpick_walk *)table->setup; break;
    }
}

static args_rc kit_walk(args_reader *reader, const kit_table *table, argpick_walk *walk) {
    args_rc result = ARGS_GIVEN;
    for (uint32_t round = 0; round < KIT_WALK_MOST; round++) {
        result = table->read.walk(reader, table->field, walk);
        if (result != ARGS_GIVEN || walk->record == NULL) return result;
    }
    return result;
}

static args_rc kit_call(args_reader *reader, const kit_table *table, kit_value *value) {
    switch (table->kind) {
    case KIT_REF: return table->read.ref(reader, table->field, &value->ref);
    case KIT_CHOICE: return table->read.choice(reader, table->field, &value->choice);
    case KIT_MAP: return table->read.map(reader, table->field, &value->map);
    case KIT_IDS: return table->read.ids(reader, table->field, &value->ids);
    case KIT_LIST: return table->read.list(reader, table->field, &value->list);
    default: return kit_walk(reader, table, &value->walk);
    }
}

static void kit_mismatch(const char *json, const char *what, const char *found) {
    if (core_buf_len(&kit_report) > 0) return;
    core_buf_put_str(&kit_report, core_str_from_cstr(json));
    core_buf_put_str(&kit_report, core_str_from_cstr(": "));
    core_buf_put_str(&kit_report, core_str_from_cstr(what));
    core_buf_put_str(&kit_report, core_str_from_cstr(" differs: "));
    core_buf_put_str(&kit_report, core_str_from_cstr(found));
}

const char *argpick_kit_run(const kit_table *table, const kit_row *row) {
    kit_value value;
    args_reader *reader = argpick_kit_open(row->json);
    args_rc result = ARGS_FAILED;
    const char *shown = NULL;
    const char *expected = row->value != NULL ? row->value : "untouched";
    kit_prepare(table, &value);
    if (reader == NULL) kit_mismatch(row->json, "opening", "");
    if (reader != NULL) result = kit_call(reader, table, &value);
    shown = argpick_kit_shown(table->kind, result, &value);
    if (result != row->result) kit_mismatch(row->json, "the result", argpick_kit_text());
    if (strcmp(argpick_kit_text(), row->text) != 0) kit_mismatch(row->json, "the text", argpick_kit_text());
    if ((result == ARGS_FAILED) != args_failing(reader)) kit_mismatch(row->json, "failing", "");
    if (strcmp(shown, expected) != 0) kit_mismatch(row->json, "the value", shown);
    return shown;
}

const char *kit_rows(const kit_table *table) {
    if (!core_buf_init(&kit_report, kit_report_storage, sizeof kit_report_storage)) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) (void)argpick_kit_run(table, &table->rows[index]);
    return core_buf_cstr(&kit_report);
}

const char *kit_long_json(const char *head, const char *item, size_t count, const char *tail) {
    core_buf_t text;
    if (!core_buf_init(&text, kit_long_storage, sizeof kit_long_storage)) return "";
    core_buf_put_str(&text, core_str_from_cstr(head));
    for (size_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, ',');
        core_buf_put_str(&text, core_str_from_cstr(item));
    }
    core_buf_put_str(&text, core_str_from_cstr(tail));
    return core_buf_cstr(&text);
}
