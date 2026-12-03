#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_BENCH_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/recon/tests/recon_world.h"

evtest_rc bench_open(void);
evtest_kit *bench_kit(void);
const recon_matches *bench_book(void);
evtest_rc bench_fold(uint16_t kind, const void *payload, uint32_t length);
bool bench_fold_log(void);
bool bench_refold_same(void);

#endif
