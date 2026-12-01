#ifndef BOOKTOOL_SRC_STATEMENT_H
#define BOOKTOOL_SRC_STATEMENT_H

#include "systems/club/books/booktool/src/booktool_internal.h"

typedef struct {
    uint8_t account;
    uint16_t statement;
    bool has_from;
    bool has_to;
    bool has_opening;
    bool has_closing;
    bool has_count;
    bool has_md5;
    uint8_t entered;
    int32_t from_day;
    int32_t to_day;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t line_count;
    uint32_t file;
    uint32_t source_file;
    uint8_t md5[BANKBOOK_CHECKSUM_BYTES];
} booktool_statement_args_t;

bool booktool_statement_args(const booktool_run_t *run, const json_value_t *args, booktool_statement_args_t *out,
                             core_buf_t *text);
#endif
