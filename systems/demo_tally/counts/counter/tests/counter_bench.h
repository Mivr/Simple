#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_TESTS_COUNTER_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_TESTS_COUNTER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

bool counter_bench_open(void);
evtest *counter_bench_get(void);
const counter_totals *counter_bench_totals(void);
evtest_rc counter_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc counter_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc counter_bench_add(uint32_t counter, int32_t amount, bool stored);
evtest_rc counter_bench_added(uint32_t counter, int64_t total, bool stored);

call_request counter_bench_call(void);
evtest_rc counter_bench_ask_add(uint32_t counter, int32_t amount, bool stored);
evtest_rc counter_bench_ask_show(uint32_t counter, bool stored);
evtest_rc counter_bench_answered(const counts_answered *answered, bool stored);
evtest_rc counter_bench_fold_outputs(void);
bool counter_bench_only_answered(const counts_answered *expected);
bool counter_bench_only_answered_of(const counts_answered *expected);

#endif
