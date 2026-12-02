#ifndef LIB_FMT_CRED_CRED_H
#define LIB_FMT_CRED_CRED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { CRED_SEGMENTS = 32, CRED_DEPTH = 4, CRED_OUT_MAX = 4096, CRED_RULES = 4, CRED_RULE_NAME_MAX = 64 };

typedef enum {
    CRED_LITERAL = 1,
    CRED_SECRET,
    CRED_TAKEN,
    CRED_GROUP,
    CRED_HMAC_SHA256,
    CRED_BASE64,
    CRED_BASE64URL,
    CRED_HEX_DECODE,
    CRED_HEX_UPPER,
    CRED_TRUNCATE,
    CRED_JSON_STRING,
    CRED_PERCENT
} cred_kind;

typedef enum { CRED_OK = 0, CRED_MALFORMED, CRED_NO_SECRET, CRED_TOO_LONG, CRED_NOT_FOUND, CRED_TWICE } cred_rc;

typedef struct {
    uint8_t kind;
    uint8_t operands;
    uint16_t bytes;
} cred_segment;

typedef core_str_t (*cred_lookup_fn)(const void *context, core_str_t name, bool taken);

typedef struct {
    cred_lookup_fn lookup;
    const void *context;
} cred_source;

typedef struct {
    core_str_t names[CRED_RULES];
    core_str_t values[CRED_RULES];
    uint8_t count;
    uint8_t reserved[7];
} cred_captured;

typedef struct {
    core_buf_t *out;
    uint8_t depth;
    uint8_t open[CRED_DEPTH];
    uint8_t reserved[3];
} cred_writer;

cred_rc cred_check(core_str_t template_bytes);
cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, core_buf_t *out);
cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured);
void cred_put_literal(cred_writer *writer, core_str_t literal);
void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name);
void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes);
void cred_close(cred_writer *writer);

#endif
