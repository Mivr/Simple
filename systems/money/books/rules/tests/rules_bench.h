#ifndef SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_BENCH_H
#define SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/rules/tests/rules_world.h"

enum { BENCH_SYSTEM = 2, BENCH_SLOT = 5, BENCH_TOOL = 7, BENCH_NO_KIND = 0xFFFF };

static const int64_t BENCH_TIME_US = 1796400000000000;

bool rules_bench_open(void);
evtest_kit *rules_bench_kit(void);
books_suggest rules_bench_request(const rules_range *range, uint32_t offset);
evtest_rc bench_suggest(const books_suggest *request);
uint32_t rules_bench_outputs(void);
uint16_t rules_bench_kind(uint32_t index);
books_answered rules_bench_answer(void);
bool rules_bench_direct(const books_suggest *request, uint32_t read_count, books_answered *answered);

#endif
