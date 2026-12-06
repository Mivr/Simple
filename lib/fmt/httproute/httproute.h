#ifndef LIB_FMT_HTTPROUTE_HTTPROUTE_H
#define LIB_FMT_HTTPROUTE_HTTPROUTE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum httproute_verb {
    HTTPROUTE_POST = 1,
    HTTPROUTE_GET,
    HTTPROUTE_HEAD,
    HTTPROUTE_PUT,
    HTTPROUTE_DELETE,
    HTTPROUTE_OPTIONS,
    HTTPROUTE_PATCH,
    HTTPROUTE_OTHER
} httproute_verb;

typedef enum httproute_rc { HTTPROUTE_SERVE = 0, HTTPROUTE_NO_PATH, HTTPROUTE_NO_VERB } httproute_rc;

enum { HTTPROUTE_ROWS_MAX = 8, HTTPROUTE_ORIGINS_MAX = 8, HTTPROUTE_PATH_MAX = 64 };

typedef struct httproute_row {
    core_str_t path;
    uint8_t verbs;
    uint8_t serve;
    uint8_t reserved[6];
} httproute_row;

typedef struct httproute_table {
    const httproute_row *rows;
    uint16_t count;
    uint8_t reserved[6];
} httproute_table;

uint8_t httproute_verb_of(core_str_t method);
bool httproute_origin(const core_str_t *origins, uint8_t count, core_str_t origin);
httproute_rc httproute_match(const httproute_table *table, core_str_t path, uint8_t verb, uint16_t *row);
bool httproute_write_bare(uint16_t status, uint8_t allow_verbs, core_buf_t *answer);
bool httproute_write_json(uint16_t status, core_str_t body, core_buf_t *answer);

#endif
