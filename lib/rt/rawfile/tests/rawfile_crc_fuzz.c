#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/rawfile/rawfile.h"

enum { ALIGN_MASK = 7 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t bitwise_crc(const uint8_t *bytes, size_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t index;
    unsigned bit;
    for (index = 0; index < count; index++) {
        crc ^= bytes[index];
        for (bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t skip;
    if (size == 0) return 0;
    skip = (size_t)(data[0] & ALIGN_MASK);
    if (skip > size) skip = size;
    if (rawfile_crc32c(data + skip, size - skip) != bitwise_crc(data + skip, size - skip)) abort();
    return 0;
}
