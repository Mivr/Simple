#ifndef LIB_FMT_CRED_CRED_H
#define LIB_FMT_CRED_CRED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CRED_SEGMENTS = 32,
    CRED_DEPTH = 8,
    CRED_VALUE_MAX = 4096,
    CRED_AUTHORIZATION_MAX = 8192,
    CRED_PATH_MAX = 2048,
    CRED_BODY_MAX = 16384,
    CRED_RULES = 4,
    CRED_PLAIN_MAX = 4,
    CRED_PLAIN_TEXT_MAX = 256,
    CRED_RULE_NAME_MAX = 64,
    CRED_ECHO_MIN = 8,
    CRED_ECHO_HEX_MIN = 10,
    CRED_ECHO_DIGITS_MIN = 12
};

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
    CRED_PERCENT,
    CRED_PLAIN_NUMBER,
    CRED_PLAIN_TEXT,
    CRED_IDENTITY
} cred_kind;

typedef enum { CRED_OK = 0, CRED_MALFORMED, CRED_NO_SECRET, CRED_TOO_LONG, CRED_NOT_FOUND, CRED_TWICE } cred_rc;

typedef enum { CRED_PLAIN_ABSENT = 0, CRED_PLAIN_GIVEN, CRED_PLAIN_CUT, CRED_PLAIN_REFUSED } cred_plain_state;

typedef struct cred_segment {
    uint8_t kind;
    uint8_t operands;
    uint16_t bytes;
} cred_segment;

typedef core_str_t (*cred_lookup_fn)(const void *context, core_str_t name, bool taken);
typedef core_str_t (*cred_identity_fn)(const void *context, core_str_t name);

typedef struct cred_source {
    cred_lookup_fn lookup;
    const void *context;
    cred_identity_fn identity;
} cred_source;

typedef struct cred_filled {
    core_buf_t *out;
    uint32_t most;
    uint8_t spans;
    uint8_t reserved[3];
    uint32_t span_start[CRED_SEGMENTS];
    uint32_t span_bytes[CRED_SEGMENTS];
} cred_filled;

typedef struct cred_captured {
    core_str_t names[CRED_RULES];
    core_str_t values[CRED_RULES];
    core_str_t plain_names[CRED_PLAIN_MAX];
    core_str_t plain_text[CRED_PLAIN_MAX];
    uint64_t plain_number[CRED_PLAIN_MAX];
    uint8_t count;
    uint8_t plain_count;
    uint8_t plain_state[CRED_PLAIN_MAX];
    uint8_t reserved[2];
} cred_captured;

typedef struct cred_writer {
    core_buf_t *out;
    uint32_t open[CRED_DEPTH];
    uint8_t depth;
    uint8_t segments;
    uint8_t reserved[6];
} cred_writer;

cred_rc cred_check(core_str_t template_bytes);
cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, cred_filled *filled);
cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured);
bool cred_text_shares(core_str_t text, core_str_t secret);

enum { CRED_INDEX_WINDOWS = 163840 };

typedef enum { CRED_INDEX_OPEN = 0, CRED_INDEX_SEALED, CRED_INDEX_FAILED } cred_index_state;

typedef struct cred_index {
    uint64_t windows[CRED_INDEX_WINDOWS];
    uint32_t mixed;
    uint32_t digits;
    uint8_t state;
    uint8_t reserved[7];
} cred_index;

cred_rc cred_fill_forms(core_str_t template_bytes, const cred_source *source, cred_filled *filled, uint32_t *forms);
void cred_index_add(cred_index *table, core_str_t value);
void cred_index_seal(cred_index *table);
bool cred_index_finds(const cred_index *table, core_str_t text);
void cred_index_wipe(cred_index *table);

void cred_put_literal(cred_writer *writer, core_str_t literal);
void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name);
void cred_put_plain(cred_writer *writer, uint8_t kind, uint32_t most, core_str_t name);
void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes);
void cred_close(cred_writer *writer);

#endif
