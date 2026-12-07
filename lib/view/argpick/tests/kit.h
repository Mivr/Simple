#ifndef LIB_VIEW_ARGPICK_TESTS_KIT_H
#define LIB_VIEW_ARGPICK_TESTS_KIT_H

#include <stddef.h>

#include "lib/view/argpick/argpick.h"

typedef enum { KIT_REF = 0, KIT_CHOICE, KIT_MAP, KIT_IDS, KIT_LIST, KIT_WALK } kit_kind;

typedef struct kit_reader {
    args_rc (*ref)(args_reader *reader, const args_field *field, args_ref *value);
    args_rc (*choice)(args_reader *reader, const args_field *field, argpick_choice *value);
    args_rc (*map)(args_reader *reader, const args_field *field, argpick_map *value);
    args_rc (*ids)(args_reader *reader, const args_field *field, argpick_ids *value);
    args_rc (*list)(args_reader *reader, const args_field *field, argpick_list *value);
    args_rc (*walk)(args_reader *reader, const args_field *field, argpick_walk *value);
} kit_reader;

typedef struct kit_row {
    const char *json;
    args_rc result;
    const char *text;
    const char *value;
} kit_row;

typedef struct kit_table {
    kit_kind kind;
    kit_reader read;
    const args_field *field;
    const void *setup;
    const kit_row *rows;
    size_t count;
} kit_table;

args_reader *argpick_kit_open(const char *json);
args_reader *kit_open_full(const char *json);
const char *argpick_kit_text(void);
const char *argpick_kit_shown(kit_kind kind, args_rc result, const void *value);
const char *argpick_kit_run(const kit_table *table, const kit_row *row);
const char *kit_rows(const kit_table *table);
const char *kit_long_json(const char *head, const char *item, size_t count, const char *tail);

#endif
