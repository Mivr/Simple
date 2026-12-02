#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"

bool cred_read_segment(core_str_t bytes, uint64_t offset, cred_segment *segment) {
    const unsigned char *raw = (const unsigned char *)bytes.ptr;
    if (raw == NULL || offset > bytes.len || bytes.len - offset < CRED_HEADER_BYTES) {
        return false;
    }
    segment->kind = raw[offset];
    segment->operands = raw[offset + 1];
    segment->bytes = (uint16_t)(raw[offset + 2] | (unsigned)raw[offset + 3] << 8);
    return true;
}

bool cred_is_leaf(uint8_t kind) {
    return kind == CRED_LITERAL || kind == CRED_SECRET || kind == CRED_TAKEN;
}

bool cred_is_operation(uint8_t kind) {
    return kind >= CRED_GROUP && kind <= CRED_PERCENT;
}

uint8_t cred_arity(uint8_t kind) {
    if (kind == CRED_HMAC_SHA256) {
        return 2;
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

uint64_t cred_payload_bytes(cred_segment segment) {
    return cred_is_leaf(segment.kind) ? segment.bytes : 0;
}

core_str_t cred_payload(core_str_t bytes, uint64_t offset, cred_segment segment) {
    core_str_t payload = {bytes.ptr + offset + CRED_HEADER_BYTES, cred_payload_bytes(segment)};
    return payload;
}

static cred_rc leaf_rc(core_str_t bytes, uint64_t offset, cred_segment segment) {
    uint64_t after = offset + CRED_HEADER_BYTES;
    if (segment.operands != 0 || bytes.len - after < segment.bytes) {
        return CRED_MALFORMED;
    }
    if (segment.kind == CRED_LITERAL) {
        return segment.bytes > CRED_OUT_MAX ? CRED_TOO_LONG : CRED_OK;
    }
    return cred_name_ok(cred_payload(bytes, offset, segment)) ? CRED_OK : CRED_MALFORMED;
}

static cred_rc operation_rc(cred_segment segment) {
    uint8_t arity = cred_arity(segment.kind);
    bool counted = arity == CRED_VARIABLE ? segment.operands >= 1 : segment.operands == arity;
    if (segment.kind == CRED_TRUNCATE) {
        return counted && segment.bytes >= 1 && segment.bytes <= CRED_OUT_MAX ? CRED_OK : CRED_MALFORMED;
    }
    return counted && segment.bytes == 0 ? CRED_OK : CRED_MALFORMED;
}

cred_rc cred_segment_rc(core_str_t bytes, uint64_t offset, cred_segment segment) {
    if (cred_is_leaf(segment.kind)) {
        return leaf_rc(bytes, offset, segment);
    }
    if (!cred_is_operation(segment.kind)) {
        return CRED_MALFORMED;
    }
    return operation_rc(segment);
}

void cred_walk_start(cred_walk *walk, core_str_t bytes, bool partial) {
    memset(walk, 0, sizeof *walk);
    walk->bytes = bytes;
    walk->partial = partial;
}

bool cred_walk_done(const cred_walk *walk) {
    return walk->offset >= walk->bytes.len;
}

static bool open_group(const cred_walk *walk, cred_segment segment) {
    return walk->partial && segment.kind == CRED_GROUP && segment.operands == 0 && segment.bytes == 0;
}

static void complete(cred_walk *walk) {
    while (walk->open > 0) {
        cred_walk_frame *frame = &walk->frames[walk->open - 1];
        frame->children++;
        if (frame->endless) {
            return;
        }
        frame->remaining--;
        if (frame->remaining > 0) {
            return;
        }
        walk->open--;
    }
}

static cred_rc push(cred_walk *walk, cred_segment segment) {
    cred_walk_frame *frame;
    if (walk->open >= CRED_OPEN_MAX) {
        return CRED_MALFORMED;
    }
    frame = &walk->frames[walk->open];
    frame->header = walk->offset;
    frame->kind = segment.kind;
    frame->remaining = segment.operands;
    frame->children = 0;
    frame->endless = segment.operands == 0;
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
    verdict = open_group(walk, segment) ? CRED_OK : cred_segment_rc(walk->bytes, walk->offset, segment);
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
    cred_walk_start(&walk, template_bytes, false);
    while (!cred_walk_done(&walk)) {
        cred_rc verdict = cred_walk_step(&walk);
        if (verdict != CRED_OK) {
            return verdict;
        }
    }
    return walk.open == 0 ? CRED_OK : CRED_MALFORMED;
}
