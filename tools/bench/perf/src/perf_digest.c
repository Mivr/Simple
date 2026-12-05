#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/bench/perf/perf.h"

static const uint64_t word_multiplier = 0x100000001b3u;
static const uint64_t word_start = 0xcbf29ce484222325u;

uint64_t perf_digest_words(const unsigned char *bytes, size_t count) {
    uint64_t value = word_start;
    size_t index = 0;
    for (; index + sizeof(uint64_t) <= count; index += sizeof(uint64_t)) {
        uint64_t word;
        memcpy(&word, bytes + index, sizeof word);
        value = (value ^ word) * word_multiplier;
    }
    for (; index < count; index++) {
        value = (value ^ bytes[index]) * word_multiplier;
    }
    return value;
}

uint64_t perf_digest_rounds(perf_digest_kind kind, const unsigned char *bytes, size_t count, uint32_t rounds) {
    uint64_t total = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        uint64_t value = kind == PERF_DIGEST_CRC ? rawfile_crc32c(bytes, count) : perf_digest_words(bytes, count);
        total ^= value + round;
    }
    return total;
}
