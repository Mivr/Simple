#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

uint16_t evlink_load16(const unsigned char *bytes) {
    return (uint16_t)((unsigned)bytes[0] | ((unsigned)bytes[1] << 8));
}

uint32_t evlink_load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint64_t evlink_load64(const unsigned char *bytes) {
    return (uint64_t)evlink_load32(bytes) | ((uint64_t)evlink_load32(bytes + 4) << 32);
}

uint64_t evlink_round8(uint64_t value) {
    return (value + 7u) & ~(uint64_t)7u;
}

bool evlink_aligned(const void *pointer) {
    return pointer != NULL && (uintptr_t)pointer % EVLINK_ALIGN == 0;
}

evlink_reader evlink_reader_of(const unsigned char *bytes, uint32_t size) {
    evlink_reader reader = {bytes, size, 0, bytes == NULL && size > 0};
    return reader;
}

const unsigned char *evlink_read_bytes(evlink_reader *reader, uint32_t count) {
    const unsigned char *start;
    if (reader->broken || (uint64_t)reader->position + count > reader->size) {
        reader->broken = true;
        return NULL;
    }
    start = reader->bytes + reader->position;
    reader->position += count;
    return start;
}

uint16_t evlink_read16(evlink_reader *reader) {
    const unsigned char *bytes = evlink_read_bytes(reader, 2);
    return bytes == NULL ? 0 : evlink_load16(bytes);
}

uint64_t evlink_read64(evlink_reader *reader) {
    const unsigned char *bytes = evlink_read_bytes(reader, 8);
    return bytes == NULL ? 0 : evlink_load64(bytes);
}

void evlink_read_zero(evlink_reader *reader, uint32_t count) {
    const unsigned char *bytes = evlink_read_bytes(reader, count);
    uint32_t index;
    for (index = 0; bytes != NULL && index < count; index++) {
        if (bytes[index] != 0) reader->broken = true;
    }
}

bool evlink_read_done(const evlink_reader *reader) {
    return !reader->broken && reader->position == reader->size;
}

static bool room_for(const evlink_writer *writer, uint32_t count) {
    return (uint64_t)writer->position + count <= writer->cap;
}

void evlink_put16(evlink_writer *writer, uint16_t value) {
    if (!room_for(writer, 2)) return;
    writer->bytes[writer->position] = (unsigned char)(value & 0xFFu);
    writer->bytes[writer->position + 1] = (unsigned char)(value >> 8);
    writer->position += 2;
}

void evlink_put32(evlink_writer *writer, uint32_t value) {
    evlink_put16(writer, (uint16_t)(value & 0xFFFFu));
    evlink_put16(writer, (uint16_t)(value >> 16));
}

void evlink_put64(evlink_writer *writer, uint64_t value) {
    evlink_put32(writer, (uint32_t)(value & 0xFFFFFFFFu));
    evlink_put32(writer, (uint32_t)(value >> 32));
}

void evlink_put_bytes(evlink_writer *writer, const unsigned char *bytes, uint32_t count) {
    if (!room_for(writer, count)) return;
    memcpy(writer->bytes + writer->position, bytes, count);
    writer->position += count;
}

void evlink_put_zero(evlink_writer *writer, uint32_t count) {
    if (!room_for(writer, count)) return;
    memset(writer->bytes + writer->position, 0, count);
    writer->position += count;
}
