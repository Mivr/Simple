#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

enum { STEP_BYTES = 8, HALF_STEP_BYTES = 4, BYTE_BITS = 8, BYTE_MASK = 0xFF };

static const uint32_t CRC_START = 0xFFFFFFFFu;
static const uint32_t CRC_FINISH = 0xFFFFFFFFu;

static uint32_t fold_lanes(uint32_t word, unsigned top_slice) {
    uint32_t folded = 0;
    unsigned lane;
    for (lane = 0; lane < HALF_STEP_BYTES; lane++) {
        unsigned slice = top_slice - lane;
        folded ^= rawfile_crc_tables[slice][(word >> (BYTE_BITS * lane)) & BYTE_MASK];
    }
    return folded;
}

static uint32_t step_whole(uint32_t crc, const unsigned char *data) {
    uint32_t low = rawfile_load32(data) ^ crc;
    uint32_t high = rawfile_load32(data + HALF_STEP_BYTES);
    return fold_lanes(low, STEP_BYTES - 1) ^ fold_lanes(high, HALF_STEP_BYTES - 1);
}

static uint32_t step_bytes(uint32_t crc, const unsigned char *data, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        crc = rawfile_crc_tables[0][(crc ^ data[index]) & BYTE_MASK] ^ (crc >> BYTE_BITS);
    }
    return crc;
}

uint32_t rawfile_crc32c(const void *bytes, size_t count) {
    const unsigned char *data = bytes;
    uint32_t crc = CRC_START;
    size_t index = 0;
    if (data == NULL) return 0;
    while (count - index >= STEP_BYTES) {
        crc = step_whole(crc, data + index);
        index += STEP_BYTES;
    }
    crc = step_bytes(crc, data + index, count - index);
    return crc ^ CRC_FINISH;
}
