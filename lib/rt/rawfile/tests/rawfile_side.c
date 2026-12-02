#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    MAGIC_BYTES = 8,
    CRC_AT = 8,
    ZERO_AT = 12,
    OFFSET_AT = 16,
    LENGTH_AT = 24,
    SIZE_AT = 32,
    HEADER_CRC_AT = 40,
    GROUP_MAX_AT = 44,
    PAIR_BYTES = 8
};

static const unsigned char side_magic[MAGIC_BYTES] = {'r', 'a', 'w', 'c', 'u', 't', '0', '1'};
static unsigned char g_before[SIDE_IMAGE_BYTES];
static unsigned char g_after[SIDE_IMAGE_BYTES];
static unsigned char g_side[SIDE_IMAGE_BYTES];
static uint64_t g_before_size;

uint32_t side_crc32c(const unsigned char *bytes, uint64_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint64_t index = 0; index < count; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0; bit < 8u; bit++) crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

static void store32(unsigned char *bytes, uint32_t value) {
    for (uint32_t index = 0; index < 4u; index++) bytes[index] = (unsigned char)((value >> (8u * index)) & 0xFFu);
}

static ports_kfs_err_t read_whole(ports_kfs_t port, core_str_t name, unsigned char *into, uint64_t *size) {
    size_t got = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, name, into, SIDE_IMAGE_BYTES, &got);
    *size = err == PORTS_KFS_OK ? got : 0;
    return err;
}

bool side_snapshot(ports_kfs_t port, core_str_t name) {
    return read_whole(port, name, g_before, &g_before_size) == PORTS_KFS_OK;
}

uint64_t side_snapshot_size(void) {
    return g_before_size;
}

const unsigned char *side_snapshot_bytes(void) {
    return g_before;
}

const unsigned char *side_file_bytes(void) {
    return g_side;
}

static bool crc_holds(const unsigned char *head, uint64_t length) {
    unsigned char pair[PAIR_BYTES];
    store32(pair, side_crc32c(head + ZERO_AT, SIDE_HEAD_BYTES - ZERO_AT));
    store32(pair + 4, side_crc32c(head + SIDE_HEAD_BYTES, length));
    return load(head + CRC_AT, 4) == side_crc32c(pair, PAIR_BYTES);
}

static bool whole_at(uint64_t size, uint64_t start, side_record *record) {
    const unsigned char *head = g_side + start;
    uint64_t length;
    if (size - start < SIDE_HEAD_BYTES || memcmp(head, side_magic, MAGIC_BYTES) != 0) return false;
    length = load(head + LENGTH_AT, 8);
    if (load(head + ZERO_AT, 4) != 0 || length > size - start - SIDE_HEAD_BYTES || !crc_holds(head, length)) return false;
    record->start = start;
    record->offset = load(head + OFFSET_AT, 8);
    record->length = length;
    record->file_size = load(head + SIZE_AT, 8);
    record->header_crc = (uint32_t)load(head + HEADER_CRC_AT, 4);
    record->group_max = (uint32_t)load(head + GROUP_MAX_AT, 4);
    return record->offset <= UINT64_MAX - length && record->offset + length == record->file_size;
}

static uint64_t next_magic(uint64_t size, uint64_t from) {
    for (uint64_t start = from; start + MAGIC_BYTES <= size; start++) {
        if (memcmp(g_side + start, side_magic, MAGIC_BYTES) == 0) return start;
    }
    return size;
}

bool side_read(ports_kfs_t port, core_str_t side_name, side_walk *walk) {
    ports_kfs_err_t err = read_whole(port, side_name, g_side, &walk->size);
    side_record record;
    uint64_t start = 0;
    walk->count = 0;
    walk->skipped = 0;
    walk->present = err != PORTS_KFS_E_NOT_FOUND;
    if (err != PORTS_KFS_OK && err != PORTS_KFS_E_NOT_FOUND) return false;
    while (start < walk->size) {
        uint64_t next;
        if (walk->count < SIDE_RECORDS_MAX && whole_at(walk->size, start, &record)) {
            walk->records[walk->count++] = record;
            start += SIDE_HEAD_BYTES + record.length;
            continue;
        }
        next = next_magic(walk->size, start + 1u);
        walk->skipped += next - start;
        start = next;
    }
    return true;
}

static bool holds_snapshot(const side_record *record, uint64_t offset, uint64_t length) {
    if (record->offset != offset || record->length != length) return false;
    if (length > g_before_size || offset > g_before_size - length) return false;
    return memcmp(g_side + record->start + SIDE_HEAD_BYTES, g_before + offset, (size_t)length) == 0;
}

uint32_t side_copies(const side_walk *walk, uint64_t offset, uint64_t length) {
    uint32_t copies = 0;
    for (uint32_t index = 0; index < walk->count; index++) copies += holds_snapshot(&walk->records[index], offset, length);
    return copies;
}

static bool byte_saved(const side_walk *walk, uint64_t position) {
    for (uint32_t index = 0; index < walk->count; index++) {
        const side_record *record = &walk->records[index];
        if (position < record->offset || position - record->offset >= record->length) continue;
        if (g_side[record->start + SIDE_HEAD_BYTES + (position - record->offset)] == g_before[position]) return true;
    }
    return false;
}

bool side_keeps_every_byte(ports_kfs_t port, core_str_t name, core_str_t side_name) {
    static side_walk walk;
    uint64_t after_size = 0;
    ports_kfs_err_t err = read_whole(port, name, g_after, &after_size);
    if ((err != PORTS_KFS_OK && err != PORTS_KFS_E_NOT_FOUND) || !side_read(port, side_name, &walk)) return false;
    for (uint64_t position = 0; position < g_before_size; position++) {
        bool kept = position < after_size && g_after[position] == g_before[position];
        if (!kept && !byte_saved(&walk, position)) return false;
    }
    return true;
}
