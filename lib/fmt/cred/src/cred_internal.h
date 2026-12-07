#ifndef LIB_FMT_CRED_SRC_CRED_INTERNAL_H
#define LIB_FMT_CRED_SRC_CRED_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

enum {
    CRED_HEADER_BYTES = 4,
    CRED_MOST_BYTES = 4,
    CRED_MAC_BYTES = 32,
    CRED_VARIABLE = 0,
    CRED_WRITER_FAILED = 0xFF,
    CRED_ALL_RULES = CRED_RULES + CRED_PLAIN_MAX,
    CRED_SHORT_ESCAPE_BYTES = 2,
    CRED_ESCAPE_DIGITS_FROM = 2,
    CRED_HEX_BASE = 16,
    CRED_BYTE_BITS = 8,
    CRED_THIRD_BYTE_SHIFT = 2 * CRED_BYTE_BITS,
    CRED_FOURTH_BYTE_SHIFT = 3 * CRED_BYTE_BITS
};

typedef enum { CRED_AS_TEMPLATE, CRED_AS_RULES } cred_role;

typedef struct cred_walk_frame {
    uint64_t header;
    uint8_t kind;
    uint8_t remaining;
} cred_walk_frame;

typedef struct cred_walk {
    core_str_t bytes;
    uint64_t offset;
    uint8_t segments;
    uint8_t open;
    uint8_t completed;
    cred_walk_frame frames[CRED_DEPTH];
} cred_walk;

typedef struct cred_frame {
    uint8_t kind;
    uint8_t remaining;
    uint16_t bytes;
    bool secret;
    bool bare;
    uint64_t start;
    uint64_t middle;
} cred_frame;

typedef struct cred_area {
    unsigned char *bytes;
    uint64_t room;
    uint64_t end;
    uint64_t most;
} cred_area;

typedef struct cred_rule {
    core_str_t name;
    uint32_t most;
    uint8_t kind;
    uint8_t dot;
} cred_rule;

bool cred_read_segment(core_str_t bytes, uint64_t offset, cred_segment *segment);
bool cred_is_leaf(uint8_t kind);
bool cred_is_plain(uint8_t kind);
bool cred_is_operation(uint8_t kind);
uint8_t cred_arity(uint8_t kind);
bool cred_name_ok(core_str_t name);
bool cred_path_ok(core_str_t name);
uint64_t cred_payload_bytes(cred_segment segment);
core_str_t cred_payload(core_str_t bytes, uint64_t offset, cred_segment segment);
cred_rc cred_segment_rc(core_str_t bytes, uint64_t offset, cred_segment segment, cred_role role);
bool cred_read_rule(core_str_t bytes, uint64_t offset, cred_rule *rule);
core_str_t cred_rule_parent(const cred_rule *rule);
core_str_t cred_rule_child(const cred_rule *rule);

void cred_walk_start(cred_walk *walk, core_str_t bytes);
cred_rc cred_walk_step(cred_walk *walk);
bool cred_walk_done(const cred_walk *walk);

void cred_base64(core_str_t input, bool url, core_buf_t *sink);
void cred_hex_upper(core_str_t input, core_buf_t *sink);
bool cred_hex_decode(unsigned char *bytes, uint64_t length, uint64_t *decoded);
bool cred_json_string(core_str_t input, core_buf_t *sink);

cred_rc cred_apply(cred_area *area, const cred_frame *frame);

void cred_wipe(void *bytes, uint64_t length);

#endif
