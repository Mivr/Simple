#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_FUZZ_GEN_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_FUZZ_GEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FUZZ_ENTRIES = 64, FUZZ_CHUNK = 24, FUZZ_RAW_FLAGS = 0xC0 };

typedef struct fuzz_model {
    uint32_t corr;
    uint32_t entries;
    uint32_t counts;
    uint32_t requests;
    uint32_t voids;
    bool raw_used;
    bool must_stop;
    uint16_t declared[FUZZ_ENTRIES + 1];
} fuzz_model;

extern fuzz_model convert_money_fuzz_generated;

void convert_money_fuzz_generate(const uint8_t *data, size_t size);

#endif
