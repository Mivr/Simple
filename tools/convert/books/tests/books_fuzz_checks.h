#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_FUZZ_CHECKS_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_FUZZ_CHECKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/frame/convert.h"

typedef struct fuzz_seen {
    uint64_t text_bytes;
    uint64_t amounts;
    uint64_t requests;
    uint32_t missing_bits;
} fuzz_seen;

void fuzz_require(bool holds);
bool fuzz_full_path(const uint8_t *data, size_t size);
bool fuzz_preset(const uint8_t *data, size_t size);
void fuzz_check_result(convert_rc result, const convert_report *report, bool preset);
void fuzz_check_records(bool raw_used);

#endif
