#include "lib/view/argnum/tests/kit.h"

#include <string.h>

enum { KIT_ARENA_BYTES = 65536, KIT_TEXT_BYTES = 1024, KIT_JSON_BYTES = 4096, KIT_REPORT_BYTES = 1024 };

static _Alignas(64) unsigned char kit_arena_storage[KIT_ARENA_BYTES];
static char kit_text_storage[KIT_TEXT_BYTES];
static char kit_json[KIT_JSON_BYTES];
static char kit_report_storage[KIT_REPORT_BYTES];
static core_arena_t kit_arena;
static core_buf_t kit_buffer;
static core_buf_t kit_report;
static args_reader kit_reader;

args_reader *argnum_kit_open(const char *json) {
    core_str_t tail = core_str_from_cstr(json);
    if (!core_arena_init(&kit_arena, kit_arena_storage, sizeof kit_arena_storage)) return NULL;
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return NULL;
    if (!args_open(&kit_reader, &kit_arena, tail, &kit_buffer)) return NULL;
    return &kit_reader;
}

const char *argnum_kit_text(void) {
    return core_buf_cstr(&kit_buffer);
}

const char *argnum_kit_member(const char *name, const char *value) {
    core_buf_t json;
    if (!core_buf_init(&json, kit_json, sizeof kit_json)) return "{}";
    core_buf_put_str(&json, core_str_from_cstr("{\""));
    core_buf_put_str(&json, core_str_from_cstr(name));
    core_buf_put_str(&json, core_str_from_cstr("\":"));
    core_buf_put_str(&json, core_str_from_cstr(value));
    core_buf_put_str(&json, core_str_from_cstr("}"));
    return core_buf_overflow(&json) ? "{}" : core_buf_cstr(&json);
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
    core_buf_put_str(&kit_report, core_str_from_cstr(argnum_kit_text()));
}

static void kit_judge(const kit_row *row, const args_reader *reader, args_rc result, int64_t value) {
    if (reader == NULL) kit_mismatch(row->json, "opening");
    if (result != row->result) kit_mismatch(row->json, "the result");
    if (strcmp(argnum_kit_text(), row->text) != 0) kit_mismatch(row->json, "the text");
    if ((result == ARGS_FAILED) != args_failing(reader)) kit_mismatch(row->json, "failing");
    if (value != (row->result == ARGS_GIVEN ? row->value : kit_untouched)) kit_mismatch(row->json, "the value");
}

const char *kit_amount_rows(const kit_amount_table *table) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) {
        const kit_row *row = &table->rows[index];
        args_reader *reader = argnum_kit_open(row->json);
        int64_t value = kit_untouched;
        args_rc result = table->read(reader, table->field, &value);
        kit_judge(row, reader, result, value);
    }
    return core_buf_cstr(&kit_report);
}

const char *kit_small_rows(const kit_small_table *table) {
    if (!kit_report_start()) return "kit: no report";
    for (size_t index = 0; index < table->count; index++) {
        const kit_row *row = &table->rows[index];
        args_reader *reader = argnum_kit_open(row->json);
        uint16_t value = (uint16_t)kit_untouched;
        args_rc result = table->read(reader, table->field, &value);
        kit_judge(row, reader, result, value);
    }
    return core_buf_cstr(&kit_report);
}

static const char *kit_one(kit_amount_reader read, const args_field *field, const kit_row *row) {
    args_reader *reader = NULL;
    int64_t read_value = kit_untouched;
    args_rc result = ARGS_FAILED;
    if (!kit_report_start()) return "kit: no report";
    reader = argnum_kit_open(row->json);
    result = read(reader, field, &read_value);
    kit_judge(row, reader, result, read_value);
    return core_buf_cstr(&kit_report);
}

const char *kit_amount_reads(kit_amount_reader read, const args_field *field, const char *value, int64_t expected) {
    kit_row row = {argnum_kit_member(field->name, value), ARGS_GIVEN, "", expected};
    return kit_one(read, field, &row);
}

const char *kit_amount_refuses(kit_amount_reader read, const args_field *field, const char *value) {
    kit_row row = {argnum_kit_member(field->name, value), ARGS_FAILED, field->bad != NULL ? field->bad : field->wrong, 0};
    return kit_one(read, field, &row);
}
