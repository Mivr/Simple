#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_FUZZ_WORLD_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_FUZZ_WORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/tests/view_files_bench.h"

enum { FUZZ_RECORDS = 14, FUZZ_ENTRIES = 9, FUZZ_REQUESTS = 7, FUZZ_PEOPLE = 5, FUZZ_IBANS = 4 };

typedef struct fuzz_random {
    uint64_t state;
} fuzz_random;

typedef struct fuzz_extent {
    uint32_t records;
    uint32_t entries;
    uint32_t requests;
    uint32_t people;
    uint32_t ibans;
    uint32_t pool;
    uint32_t ledger_pool;
} fuzz_extent;

uint64_t view_files_fuzz_next(fuzz_random *random);
uint32_t view_files_fuzz_below(fuzz_random *random, uint32_t limit);
uint32_t view_files_fuzz_skewed(fuzz_random *random, uint32_t rare, uint32_t wide, uint32_t narrow);
void view_files_fuzz_world_clear(const fuzz_extent *extent);
fuzz_extent view_files_fuzz_world_records(fuzz_random *random);
void view_files_fuzz_world_extremes(fuzz_random *random, fuzz_extent *extent);
int64_t view_files_fuzz_world_now(fuzz_random *random);

#endif
