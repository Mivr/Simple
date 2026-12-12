#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"

enum { HEADER_SIZE_AT = 2, HMAC_OPERANDS = 2, THIRD_BYTE_AT = 2, FOURTH_BYTE_AT = 3 };

bool cred_read_segment(core_str_t bytes, uint64_t offset, cred_segment *segment) {
    const unsigned char *raw = (const unsigned char *)bytes.ptr;
    if (raw == NULL || offset > bytes.len || bytes.len - offset < CRED_HEADER_BYTES) {
        return false;
    }
    segment->kind = raw[offset];
    segment->operands = raw[offset + 1];
    segment->bytes = (uint16_t)(raw[offset + HEADER_SIZE_AT] | (unsigned)raw[offset + HEADER_SIZE_AT + 1] << CRED_BYTE_BITS);
    return true;
}

bool cred_is_leaf(uint8_t kind) {
    return kind == CRED_LITERAL || kind == CRED_SECRET || kind == CRED_TAKEN || kind == CRED_IDENTITY;
}

bool cred_is_plain(uint8_t kind) {
    return kind == CRED_PLAIN_NUMBER || kind == CRED_PLAIN_TEXT;
}

bool cred_is_operation(uint8_t kind) {
    return kind >= CRED_GROUP && kind <= CRED_PERCENT;
}

uint8_t cred_arity(uint8_t kind) {
    if (kind == CRED_HMAC_SHA256) {
        return HMAC_OPERANDS;
    }
    if (kind == CRED_GROUP || !cred_is_operation(kind)) {
        return CRED_VARIABLE;
    }
    return 1;
}

static bool name_symbol(char symbol) {
    bool letter = (symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z');
    bool digit = symbol >= '0' && symbol <= '9';
    return letter || digit || symbol == '_' || symbol == '-' || symbol == '.';
}

bool cred_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0 || name.len > CRED_RULE_NAME_MAX) {
        return false;
    }
    for (uint64_t index = 0; index < name.len; index++) {
        if (!name_symbol(name.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool cred_path_ok(core_str_t name) {
    uint64_t dots = 0;
    if (!cred_name_ok(name) || name.ptr[0] == '.' || name.ptr[name.len - 1] == '.') {
        return false;
    }
    for (uint64_t index = 0; index < name.len; index++) {
        dots += name.ptr[index] == '.' ? 1 : 0;
    }
    return dots <= 1;
}

uint64_t cred_payload_bytes(cred_segment segment) {
    return cred_is_leaf(segment.kind) || cred_is_plain(segment.kind) ? segment.bytes : 0;
}

core_str_t cred_payload(core_str_t bytes, uint64_t offset, cred_segment segment) {
    core_str_t payload = {bytes.ptr + offset + CRED_HEADER_BYTES, cred_payload_bytes(segment)};
    return payload;
}

static cred_rc leaf_rc(core_str_t bytes, uint64_t offset, cred_segment segment, cred_role role) {
    core_str_t name = cred_payload(bytes, offset, segment);
    if (segment.operands != 0 || bytes.len - offset - CRED_HEADER_BYTES < segment.bytes) {
        return CRED_MALFORMED;
    }
    if (role == CRED_AS_RULES) {
        return segment.kind == CRED_TAKEN && cred_path_ok(name) ? CRED_OK : CRED_MALFORMED;
    }
    if (segment.kind == CRED_LITERAL) {
        return segment.bytes > CRED_BODY_MAX ? CRED_TOO_LONG : CRED_OK;
    }
    return cred_name_ok(name) ? CRED_OK : CRED_MALFORMED;
}

static uint32_t read_most(core_str_t payload) {
    const unsigned char *raw = (const unsigned char *)payload.ptr;
    return (uint32_t)raw[0] | (uint32_t)raw[1] << CRED_BYTE_BITS | (uint32_t)raw[THIRD_BYTE_AT] << CRED_THIRD_BYTE_SHIFT |
           (uint32_t)raw[FOURTH_BYTE_AT] << CRED_FOURTH_BYTE_SHIFT;
}

static cred_rc plain_rc(core_str_t bytes, uint64_t offset, cred_segment segment, cred_role role) {
    core_str_t payload = cred_payload(bytes, offset, segment);
    core_str_t name = {payload.ptr + CRED_MOST_BYTES, payload.len - CRED_MOST_BYTES};
    uint32_t most;
    if (role != CRED_AS_RULES || segment.operands != 0 || segment.bytes <= CRED_MOST_BYTES) {
        return CRED_MALFORMED;
    }
    if (bytes.len - offset - CRED_HEADER_BYTES < segment.bytes || !cred_path_ok(name)) {
        return CRED_MALFORMED;
    }
    most = read_most(payload);
    if (segment.kind == CRED_PLAIN_TEXT && (most == 0 || most > CRED_PLAIN_TEXT_MAX)) {
        return CRED_MALFORMED;
    }
    return CRED_OK;
}

static cred_rc operation_rc(cred_segment segment, cred_role role) {
    uint8_t arity = cred_arity(segment.kind);
    bool counted = arity == CRED_VARIABLE ? segment.operands >= 1 : segment.operands == arity;
    if (role != CRED_AS_TEMPLATE) {
        return CRED_MALFORMED;
    }
    if (segment.kind == CRED_TRUNCATE) {
        return counted && segment.bytes >= 1 && segment.bytes <= CRED_BODY_MAX ? CRED_OK : CRED_MALFORMED;
    }
    return counted && segment.bytes == 0 ? CRED_OK : CRED_MALFORMED;
}

cred_rc cred_segment_rc(core_str_t bytes, uint64_t offset, cred_segment segment, cred_role role) {
    if (cred_is_leaf(segment.kind)) {
        return leaf_rc(bytes, offset, segment, role);
    }
    if (cred_is_plain(segment.kind)) {
        return plain_rc(bytes, offset, segment, role);
    }
    if (!cred_is_operation(segment.kind)) {
        return CRED_MALFORMED;
    }
    return operation_rc(segment, role);
}

static uint8_t dot_of(core_str_t name) {
    uint64_t dot = 0;
    while (dot < name.len && name.ptr[dot] != '.') {
        dot++;
    }
    return dot < name.len ? (uint8_t)dot : 0;
}

bool cred_read_rule(core_str_t bytes, uint64_t offset, cred_rule *rule) {
    cred_segment segment;
    core_str_t payload;
    memset(rule, 0, sizeof *rule);
    if (!cred_read_segment(bytes, offset, &segment) || cred_segment_rc(bytes, offset, segment, CRED_AS_RULES) != CRED_OK) {
        return false;
    }
    payload = cred_payload(bytes, offset, segment);
    rule->kind = segment.kind;
    rule->name = payload;
    if (cred_is_plain(segment.kind)) {
        rule->most = read_most(payload);
        rule->name = (core_str_t){payload.ptr + CRED_MOST_BYTES, payload.len - CRED_MOST_BYTES};
    }
    rule->dot = dot_of(rule->name);
    return true;
}

core_str_t cred_rule_parent(const cred_rule *rule) {
    core_str_t parent = {rule->name.ptr, rule->dot};
    return parent;
}

core_str_t cred_rule_child(const cred_rule *rule) {
    uint64_t skip = rule->dot == 0 ? 0 : (uint64_t)rule->dot + 1;
    core_str_t child = {rule->name.ptr + skip, rule->name.len - skip};
    return child;
}

void cred_walk_start(cred_walk *walk, core_str_t bytes) {
    memset(walk, 0, sizeof *walk);
    walk->bytes = bytes;
}

bool cred_walk_done(const cred_walk *walk) {
    return walk->offset >= walk->bytes.len;
}

static void complete(cred_walk *walk) {
    while (walk->open > 0) {
        cred_walk_frame *frame = &walk->frames[walk->open - 1];
        frame->remaining--;
        if (frame->remaining > 0) {
            return;
        }
        walk->open--;
    }
    walk->completed++;
}

static cred_rc push(cred_walk *walk, cred_segment segment) {
    cred_walk_frame *frame;
    if (walk->open >= CRED_DEPTH) {
        return CRED_MALFORMED;
    }
    frame = &walk->frames[walk->open];
    frame->header = walk->offset;
    frame->kind = segment.kind;
    frame->remaining = segment.operands;
    walk->open++;
    walk->offset += CRED_HEADER_BYTES;
    return CRED_OK;
}

cred_rc cred_walk_step(cred_walk *walk) {
    cred_segment segment;
    cred_rc verdict;
    if (walk->segments >= CRED_SEGMENTS || !cred_read_segment(walk->bytes, walk->offset, &segment)) {
        return CRED_MALFORMED;
    }
    verdict = cred_segment_rc(walk->bytes, walk->offset, segment, CRED_AS_TEMPLATE);
    if (verdict != CRED_OK) {
        return verdict;
    }
    walk->segments++;
    if (!cred_is_leaf(segment.kind)) {
        return push(walk, segment);
    }
    walk->offset += CRED_HEADER_BYTES + segment.bytes;
    complete(walk);
    return CRED_OK;
}

cred_rc cred_check(core_str_t template_bytes) {
    cred_walk walk;
    if (template_bytes.ptr == NULL && template_bytes.len > 0) {
        return CRED_MALFORMED;
    }
    cred_walk_start(&walk, template_bytes);
    while (!cred_walk_done(&walk)) {
        cred_rc verdict = cred_walk_step(&walk);
        if (verdict != CRED_OK) {
            return verdict;
        }
    }
    return walk.open == 0 ? CRED_OK : CRED_MALFORMED;
}
