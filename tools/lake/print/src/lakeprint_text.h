#ifndef TOOLS_LAKE_PRINT_SRC_LAKEPRINT_TEXT_H
#define TOOLS_LAKE_PRINT_SRC_LAKEPRINT_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/print/lakeprint.h"

typedef struct lakeprint_sink {
    lakeprint_write_fn write;
    void *context;
} lakeprint_sink;

typedef struct lakeprint_line {
    lakeprint_sink sink;
    char *text;
    uint32_t capacity;
    uint32_t used;
    bool failed;
} lakeprint_line;

void lakeprint_line_start(lakeprint_line *line, lakeprint_sink sink, char *text, uint32_t capacity);
void lakeprint_put_text(lakeprint_line *line, const char *text);
void lakeprint_put_char(lakeprint_line *line, char character);
void lakeprint_put_u64(lakeprint_line *line, uint64_t value);
void lakeprint_put_i64(lakeprint_line *line, int64_t value);
void lakeprint_put_hex(lakeprint_line *line, const unsigned char *bytes, uint32_t count);
bool lakeprint_line_end(lakeprint_line *line);

#endif
