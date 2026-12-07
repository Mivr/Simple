#ifndef LIB_VIEW_ARGTEXT_TESTS_KIT_H
#define LIB_VIEW_ARGTEXT_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"

typedef args_rc (*kit_text_reader)(args_reader *reader, const args_field *field, core_str_t *value);
typedef args_rc (*kit_number_reader)(args_reader *reader, const args_field *field, uint64_t *value);

typedef struct kit_row {
    const char *json;
    args_rc result;
    const char *text;
    const char *value;
    size_t value_len;
} kit_row;

typedef struct kit_number_row {
    const char *json;
    args_rc result;
    const char *text;
    uint64_t value;
} kit_number_row;

typedef struct kit_table {
    kit_text_reader read;
    const args_field *field;
    const kit_row *rows;
    size_t count;
} kit_table;

typedef struct kit_number_table {
    kit_number_reader read;
    const args_field *field;
    const kit_number_row *rows;
    size_t count;
} kit_number_table;

args_reader *argtext_kit_open(const char *json);
const char *kit_text(void);
const char *kit_filled(const char *name, char fill, size_t count);
const char *argtext_kit_rows(const kit_table *table);
const char *kit_number_rows(const kit_number_table *table);

#endif
