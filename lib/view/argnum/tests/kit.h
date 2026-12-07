#ifndef LIB_VIEW_ARGNUM_TESTS_KIT_H
#define LIB_VIEW_ARGNUM_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/argnum/argnum.h"

typedef args_rc (*kit_amount_reader)(args_reader *reader, const args_field *field, int64_t *value);
typedef args_rc (*kit_small_reader)(args_reader *reader, const args_field *field, uint16_t *value);

typedef struct kit_row {
    const char *json;
    args_rc result;
    const char *text;
    int64_t value;
} kit_row;

typedef struct kit_amount_table {
    kit_amount_reader read;
    const args_field *field;
    const kit_row *rows;
    size_t count;
} kit_amount_table;

typedef struct kit_small_table {
    kit_small_reader read;
    const args_field *field;
    const kit_row *rows;
    size_t count;
} kit_small_table;

static const int64_t kit_untouched = 777;

args_reader *argnum_kit_open(const char *json);
const char *argnum_kit_text(void);
const char *kit_amount_rows(const kit_amount_table *table);
const char *kit_small_rows(const kit_small_table *table);
const char *argnum_kit_member(const char *name, const char *value);
const char *kit_amount_reads(kit_amount_reader read, const args_field *field, const char *value, int64_t expected);
const char *kit_amount_refuses(kit_amount_reader read, const args_field *field, const char *value);

#endif
