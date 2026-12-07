#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_FUZZ_CHECKS_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_FUZZ_CHECKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/frame/convert.h"

enum { FUZZ_LETTERS = 26 };

void convert_money_fuzz_require(bool holds);
bool fuzz_full_path(const uint8_t *data, size_t size);
void fuzz_check_result(convert_rc result, const convert_report *report, bool raw_used, bool must_stop);
void fuzz_check_pools(bool raw_used);
void fuzz_check_records(const uint16_t *declared, uint32_t entries, bool raw_used);

#endif
