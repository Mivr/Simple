#include "lib/fmt/cred/src/cred_internal.h"

enum { LOW_BYTE = 0xFF };

static bool usable(const cred_writer *writer) {
    return writer != NULL && writer->out != NULL && writer->depth <= CRED_DEPTH && writer->segments <= CRED_SEGMENTS &&
           !core_buf_overflow(writer->out);
}

static void fail(cred_writer *writer) {
    writer->depth = CRED_WRITER_FAILED;
    core_buf_put(writer->out, NULL, 1);
}

static bool inner_children(const cred_writer *writer, uint8_t *children) {
    core_str_t written = core_buf_str(writer->out);
    uint64_t header = writer->open[writer->depth - 1];
    core_str_t inside;
    cred_walk walk;
    if (header >= written.len || written.len - header < CRED_HEADER_BYTES || !cred_is_operation((uint8_t)written.ptr[header])) {
        return false;
    }
    inside = (core_str_t){written.ptr + header + CRED_HEADER_BYTES, written.len - header - CRED_HEADER_BYTES};
    cred_walk_start(&walk, inside);
    while (!cred_walk_done(&walk)) {
        if (cred_walk_step(&walk) != CRED_OK) {
            return false;
        }
    }
    *children = walk.completed;
    return walk.open == 0;
}

static uint8_t inner_kind(const cred_writer *writer) {
    return (uint8_t)writer->out->data[writer->open[writer->depth - 1]];
}

static bool room_for_operand(const cred_writer *writer) {
    uint8_t children = 0;
    uint8_t arity;
    if (writer->segments >= CRED_SEGMENTS || (writer->segments == 0 && core_buf_len(writer->out) != 0)) {
        return false;
    }
    if (writer->depth == 0) {
        return true;
    }
    if (!inner_children(writer, &children)) {
        return false;
    }
    arity = cred_arity(inner_kind(writer));
    return arity == CRED_VARIABLE || children < arity;
}

static void put_header(core_buf_t *out, uint8_t kind, uint8_t operands, uint16_t bytes) {
    unsigned char header[CRED_HEADER_BYTES] = {kind, operands, (unsigned char)(bytes & LOW_BYTE),
                                               (unsigned char)(bytes >> CRED_BYTE_BITS)};
    core_buf_put(out, header, sizeof header);
}

static void put_leaf(cred_writer *writer, uint8_t kind, core_str_t text) {
    if (!room_for_operand(writer)) {
        fail(writer);
        return;
    }
    put_header(writer->out, kind, 0, (uint16_t)text.len);
    core_buf_put(writer->out, text.ptr, text.len);
    writer->segments++;
}

void cred_put_literal(cred_writer *writer, core_str_t literal) {
    if (!usable(writer)) {
        return;
    }
    if (literal.len > CRED_BODY_MAX || (literal.ptr == NULL && literal.len > 0)) {
        fail(writer);
        return;
    }
    put_leaf(writer, CRED_LITERAL, literal);
}

void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name) {
    bool named = (kind == CRED_SECRET || kind == CRED_IDENTITY) && cred_name_ok(name);
    bool fits = named || (kind == CRED_TAKEN && cred_path_ok(name));
    if (!usable(writer)) {
        return;
    }
    if (!fits) {
        fail(writer);
        return;
    }
    put_leaf(writer, kind, name);
}

static bool plain_ok(uint8_t kind, uint32_t most, core_str_t name) {
    if (kind == CRED_PLAIN_TEXT) {
        return most >= 1 && most <= CRED_PLAIN_TEXT_MAX && cred_path_ok(name);
    }
    return kind == CRED_PLAIN_NUMBER && cred_path_ok(name);
}

void cred_put_plain(cred_writer *writer, uint8_t kind, uint32_t most, core_str_t name) {
    unsigned char bound[CRED_MOST_BYTES] = {(unsigned char)(most & LOW_BYTE), (unsigned char)(most >> CRED_BYTE_BITS & LOW_BYTE),
                                            (unsigned char)(most >> CRED_THIRD_BYTE_SHIFT & LOW_BYTE), (unsigned char)(most >> CRED_FOURTH_BYTE_SHIFT)};
    if (!usable(writer)) {
        return;
    }
    if (!plain_ok(kind, most, name) || writer->depth != 0 || !room_for_operand(writer)) {
        fail(writer);
        return;
    }
    put_header(writer->out, kind, 0, (uint16_t)(CRED_MOST_BYTES + name.len));
    core_buf_put(writer->out, bound, sizeof bound);
    core_buf_put(writer->out, name.ptr, name.len);
    writer->segments++;
}

static bool opening_ok(uint8_t kind, uint16_t bytes) {
    if (!cred_is_operation(kind)) {
        return false;
    }
    if (kind == CRED_TRUNCATE) {
        return bytes >= 1 && bytes <= CRED_BODY_MAX;
    }
    return bytes == 0;
}

void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes) {
    if (!usable(writer)) {
        return;
    }
    if (!opening_ok(kind, bytes) || writer->depth >= CRED_DEPTH || !room_for_operand(writer)) {
        fail(writer);
        return;
    }
    writer->open[writer->depth] = (uint32_t)core_buf_len(writer->out);
    put_header(writer->out, kind, cred_arity(kind), bytes);
    writer->depth++;
    writer->segments++;
}

void cred_close(cred_writer *writer) {
    uint8_t children = 0;
    uint8_t arity;
    if (!usable(writer)) {
        return;
    }
    if (writer->depth == 0 || !inner_children(writer, &children)) {
        fail(writer);
        return;
    }
    arity = cred_arity(inner_kind(writer));
    if ((arity == CRED_VARIABLE && children == 0) || (arity != CRED_VARIABLE && children != arity)) {
        fail(writer);
        return;
    }
    writer->out->data[writer->open[writer->depth - 1] + 1] = (char)children;
    writer->depth--;
    writer->open[writer->depth] = 0;
}
