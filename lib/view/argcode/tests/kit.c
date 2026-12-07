#include "lib/view/argcode/tests/kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 131072, KIT_TEXT_BYTES = 4096, KIT_REPORT_BYTES = 1024, KIT_PLAIN_BYTES = 512 };

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_report_storage[KIT_REPORT_BYTES];
static char kit_plain_storage[KIT_PLAIN_BYTES];
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static core_buf_t kit_report;
static args_reader kit_reader_state;

static const char kit_untouched[] = "untouched";

args_reader *argcode_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader_state, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader_state;
}

args_reader *argcode_kit_open_full(const char *json) {
    args_reader *reader = argcode_kit_open(json);
    size_t room = core_arena_capacity(&kit_arena) - core_arena_used(&kit_arena);
    if (reader == NULL || (room > 0 && core_arena_alloc(&kit_arena, room, 1) == NULL)) return NULL;
    return reader;
}

const char *argcode_kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

static bool kit_report_start(void) {
    return core_buf_init(&kit_report, kit_report_storage, sizeof kit_report_storage);
}

static void kit_mismatch(const char *json, const char *what) {
    if (core_buf_len(&kit_report) > 0) return;
    core_buf_put_str(&kit_report, core_str_from_cstr(json));
    core_buf_put_str(&kit_report, core_str_from_cstr(": "));
    core_buf_put_str(&kit_report, core_str_from_cstr(what));
    core_buf_put_str(&kit_report, core_str_from_cstr(" differs; text was: "));
    core_buf_put_str(&kit_report, core_str_from_cstr(argcode_kit_text()));
}

static bool kit_same_value(const kit_row *row, core_str_t value) {
    core_str_t expected = core_str_from_cstr(row->result == ARGS_GIVEN ? row->value : kit_untouched);
    return core_str_eq(value, expected);
}

static void kit_row_check(const kit_table *table, const kit_row *row) {
    args_reader *reader = argcode_kit_open(row->json);
    core_str_t value = core_str_from_cstr(kit_untouched);
    args_rc result = table->read(reader, table->field, &value);
    if (reader == NULL) kit_mismatch(row->json, "opening");
    if (result != row->result) kit_mismatch(row->json, "the result");
    if (strcmp(argcode_kit_text(), row->text) != 0) kit_mismatch(row->json, "the text");
    if ((result == ARGS_FAILED) != args_failing(reader)) kit_mismatch(row->json, "failing");
    if (!kit_same_value(row, value)) kit_mismatch(row->json, "the value");
}

const char *argcode_kit_rows(const kit_table *table) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) kit_row_check(table, &table->rows[index]);
    return core_buf_cstr(&kit_report);
}

static core_str_t kit_compacted(core_str_t given) {
    size_t kept = 0;
    for (size_t index = 0; index < given.len && kept < KIT_PLAIN_BYTES; index++) {
        char symbol = given.ptr[index];
        if (symbol == ' ') continue;
        kit_plain_storage[kept++] = symbol >= 'a' && symbol <= 'z' ? (char)(symbol - 'a' + 'A') : symbol;
    }
    return (core_str_t){kit_plain_storage, kept};
}

static void kit_agree_row(const kit_table *table, const kit_row *row, kit_valid valid, kit_plain plain) {
    args_reader *reader = argcode_kit_open(row->json);
    core_str_t given = {NULL, 0};
    if (reader == NULL || !json_get_str(args_value(reader, table->field->name), &given)) return;
    if (plain == KIT_COMPACTED) given = kit_compacted(given);
    if (valid(given) != (row->result == ARGS_GIVEN)) kit_mismatch(row->json, "the validity function");
}

const char *kit_agree(const kit_table *table, kit_valid valid, kit_plain plain) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) kit_agree_row(table, &table->rows[index], valid, plain);
    return core_buf_cstr(&kit_report);
}
