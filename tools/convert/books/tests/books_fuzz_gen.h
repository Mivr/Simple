#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_FUZZ_GEN_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_FUZZ_GEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FUZZ_OPS = 40, FUZZ_CHUNK = 6, FUZZ_KINDS = 32 };

typedef struct fuzz_model {
    uint32_t counts[FUZZ_KINDS];
    uint64_t amounts;
    uint32_t cut;
    uint64_t requests;
    uint64_t text_bytes;
    uint32_t next_line;
    uint32_t next_match;
    uint32_t live_match;
    bool based;
    bool raw_used;
    bool must_stop;
    int32_t closed_days[FUZZ_OPS];
    uint32_t n_closed;
    int32_t report_days[FUZZ_OPS];
    uint32_t n_reports;
} fuzz_model;

extern fuzz_model fuzz_generated;

void fuzz_valid_bytes(uint64_t seed, uint8_t *bytes, size_t size);
void fuzz_generate(const uint8_t *data, size_t size);
char fuzz_letter(uint32_t owner, uint32_t field, uint32_t index);
char fuzz_code_letter(uint32_t owner, uint32_t field, uint32_t index);

#endif
