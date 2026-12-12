#ifndef LIB_MOD_DECLARE_TESTS_DECLARE_LITE_H
#define LIB_MOD_DECLARE_TESTS_DECLARE_LITE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/declare.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/rt/evcontract/evcontract.h"

enum { LITE_HANDLE_TICK = 0, LITE_HANDLE_STARTED = 1, LITE_HANDLE_REFUSED = 2 };

enum { LITE_FOLD_ROW = 0, LITE_FOLD_VERDICT = 1, LITE_FOLD_TICK = 2, LITE_FOLD_REFUSED = 3, LITE_FOLD_STARTED = 4,
       LITE_FOLD_WAKE = 5 };

void lite_open(bench_set set, call_address own);
bench_set lite_set(void);
const declare_progress *lite_progress(void);
const declare_wait *lite_wait(uint8_t row_kind, uint16_t row);

bool lite_tick(uint32_t missed, bool refused);
bool lite_start(bool refused);
bool lite_fold_verdict(const endpoints_verdict *verdict);
bool lite_fold_row(const declare_row *row);
bool lite_fold_refused(uint64_t origin_seq, uint16_t reason);

uint32_t lite_sent(void);
bool lite_sent_row(uint32_t nth, declare_row *row);
bool lite_expected(uint8_t row_kind, uint16_t row, bench_wire *wire);
bool lite_row_matches(uint32_t nth, uint8_t row_kind, uint16_t row);

#endif
