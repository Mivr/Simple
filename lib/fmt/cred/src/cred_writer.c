#include "lib/fmt/cred/src/cred_internal.h"

enum { LOW_BYTE = 0xFF };

static bool usable(const cred_writer *writer) {
    return writer != NULL && writer->out != NULL && writer->depth <= CRED_OPEN_MAX && !core_buf_overflow(writer->out);
}

static void fail(cred_writer *writer) {
    writer->depth = CRED_WRITER_FAILED;
    core_buf_put(writer->out, NULL, 1);
}

static bool survey(const cred_writer *writer, cred_walk *walk) {
    cred_walk_start(walk, core_buf_str(writer->out), true);
    while (!cred_walk_done(walk)) {
        if (cred_walk_step(walk) != CRED_OK) {
            return false;
        }
    }
    return true;
}

static bool room_for_segment(const cred_writer *writer, cred_walk *walk) {
    return survey(writer, walk) && walk->segments < CRED_SEGMENTS && walk->open == writer->depth;
}

static void put_header(core_buf_t *out, uint8_t kind, uint8_t operands, uint16_t bytes) {
    unsigned char header[CRED_HEADER_BYTES] = {kind, operands, (unsigned char)(bytes & LOW_BYTE),
                                               (unsigned char)(bytes >> 8)};
    core_buf_put(out, header, sizeof header);
}

static void put_leaf(cred_writer *writer, uint8_t kind, core_str_t text) {
    cred_walk walk;
    if (!room_for_segment(writer, &walk)) {
        fail(writer);
        return;
    }
    put_header(writer->out, kind, 0, (uint16_t)text.len);
    core_buf_put(writer->out, text.ptr, text.len);
}

void cred_put_literal(cred_writer *writer, core_str_t literal) {
    if (!usable(writer)) {
        return;
    }
    if (literal.len > CRED_OUT_MAX || (literal.ptr == NULL && literal.len > 0)) {
        fail(writer);
        return;
    }
    put_leaf(writer, CRED_LITERAL, literal);
}

void cred_put_name(cred_writer *writer, uint8_t kind, core_str_t name) {
    if (!usable(writer)) {
        return;
    }
    if ((kind != CRED_SECRET && kind != CRED_TAKEN) || !cred_name_ok(name)) {
        fail(writer);
        return;
    }
    put_leaf(writer, kind, name);
}

static bool opening_ok(uint8_t kind, uint16_t bytes) {
    if (!cred_is_operation(kind)) {
        return false;
    }
    if (kind == CRED_TRUNCATE) {
        return bytes >= 1 && bytes <= CRED_OUT_MAX;
    }
    return bytes == 0;
}

void cred_open(cred_writer *writer, uint8_t kind, uint16_t bytes) {
    cred_walk walk;
    if (!usable(writer)) {
        return;
    }
    if (!opening_ok(kind, bytes) || !room_for_segment(writer, &walk) || walk.open >= CRED_OPEN_MAX) {
        fail(writer);
        return;
    }
    put_header(writer->out, kind, cred_arity(kind), bytes);
    writer->depth++;
}

static bool close_group(cred_writer *writer, const cred_walk *walk) {
    const cred_walk_frame *frame;
    if (walk->open == 0 || walk->open != writer->depth) {
        return false;
    }
    frame = &walk->frames[walk->open - 1];
    if (!frame->endless || frame->children == 0) {
        return false;
    }
    writer->out->data[frame->header + 1] = (char)frame->children;
    return true;
}

void cred_close(cred_writer *writer) {
    cred_walk walk;
    if (!usable(writer)) {
        return;
    }
    if (writer->depth == 0 || !survey(writer, &walk)) {
        fail(writer);
        return;
    }
    if (walk.open < writer->depth || close_group(writer, &walk)) {
        writer->depth--;
        return;
    }
    fail(writer);
}
