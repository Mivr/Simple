#include "lib/view/argtext/tests/kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 131072, KIT_TEXT_BYTES = 4096, KIT_JSON_BYTES = 16384, KIT_REPORT_BYTES = 1024 };

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_json[KIT_JSON_BYTES];
static char kit_report_storage[KIT_REPORT_BYTES];
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static core_buf_t kit_report;
static args_reader kit_reader;

static const char kit_untouched[] = "untouched";
static const uint64_t kit_untouched_number = 777;

args_reader *argtext_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader;
}

const char *kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

const char *kit_filled(const char *name, char fill, size_t count) {
    size_t name_len = strlen(name);
    size_t used = 0;
    if (name_len + count + 7 > sizeof kit_json) return "{}";
    kit_json[used++] = '{';
    kit_json[used++] = '"';
    memcpy(kit_json + used, name, name_len);
    used += name_len;
    memcpy(kit_json + used, "\":\"", 3);
    used += 3;
    memset(kit_json + used, fill, count);
    used += count;
    memcpy(kit_json + used, "\"}", 3);
    return kit_json;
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
    core_buf_put_str(&kit_report, core_str_from_cstr(kit_text()));
}

static bool kit_same_value(const kit_row *row, core_str_t value) {
    size_t expected_len = row->value_len != 0 || row->value == NULL ? row->value_len : strlen(row->value);
    core_str_t expected = row->result == ARGS_GIVEN ? (core_str_t){row->value, expected_len}
                                                    : core_str_from_cstr(kit_untouched);
    return core_str_eq(value, expected);
}

static void kit_row_check(const kit_table *table, const kit_row *row) {
    args_reader *reader = argtext_kit_open(row->json);
    core_str_t value = core_str_from_cstr(kit_untouched);
    args_rc result = table->read(reader, table->field, &value);
    if (reader == NULL) kit_mismatch(row->json, "opening");
    if (result != row->result) kit_mismatch(row->json, "the result");
    if (strcmp(kit_text(), row->text) != 0) kit_mismatch(row->json, "the text");
    if ((result == ARGS_FAILED) != args_failing(reader)) kit_mismatch(row->json, "failing");
    if (!kit_same_value(row, value)) kit_mismatch(row->json, "the value");
}

const char *argtext_kit_rows(const kit_table *table) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) kit_row_check(table, &table->rows[index]);
    return core_buf_cstr(&kit_report);
}

static void kit_number_row_check(const kit_number_table *table, const kit_number_row *row) {
    args_reader *reader = argtext_kit_open(row->json);
    uint64_t value = kit_untouched_number;
    args_rc result = table->read(reader, table->field, &value);
    if (reader == NULL) kit_mismatch(row->json, "opening");
    if (result != row->result) kit_mismatch(row->json, "the result");
    if (strcmp(kit_text(), row->text) != 0) kit_mismatch(row->json, "the text");
    if ((result == ARGS_FAILED) != args_failing(reader)) kit_mismatch(row->json, "failing");
    if (value != (row->result == ARGS_GIVEN ? row->value : kit_untouched_number)) kit_mismatch(row->json, "the value");
}

const char *kit_number_rows(const kit_number_table *table) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) kit_number_row_check(table, &table->rows[index]);
    return core_buf_cstr(&kit_report);
}
