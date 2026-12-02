#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_TESTS_DESK_BENCH_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_TESTS_DESK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum {
    DESK_BENCH_FOREIGN_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    DESK_BENCH_FOREIGN_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    DESK_BENCH_FOREIGN_REFUSED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

extern const ev_catalog desk_bench_foreign;

bool desk_bench_open(void);
evtest *desk_bench_get(void);
const desk_book *desk_bench_book(void);
const desk_roster *desk_bench_roster(void);
evtest_rc desk_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc desk_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc desk_bench_ask(uint32_t request, uint32_t counter, int32_t amount, const char *label);
evtest_rc desk_bench_ask_stored(uint32_t request, uint32_t counter, int32_t amount, const char *label);
evtest_rc desk_bench_added(uint64_t ticket, int64_t total, uint32_t counter, bool stored);
evtest_rc desk_bench_refused(uint64_t ticket, uint32_t counter, uint16_t reason, bool stored);
evtest_rc desk_bench_fold_ask(uint32_t request, bool stored);
evtest_rc desk_bench_fold_waiting(uint32_t request, bool stored);
evtest_rc desk_bench_fold_answer(uint32_t request, uint16_t outcome, bool stored);
evtest_rc desk_bench_fold_present(uint16_t system, bool stored);
bool desk_bench_fold_outputs(void);
bool desk_bench_only_output(uint16_t kind, const void *expected, uint32_t bytes);
bool desk_bench_output_is(uint32_t index, uint16_t kind, const void *expected, uint32_t bytes);
bool desk_bench_bit(const uint64_t *bitmap, uint32_t request);

#endif
