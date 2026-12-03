#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/reservations/base_empty.h"
#include "tools/parity/cases/reservations/base_full.h"
#include "tools/parity/cases/reservations/base_pool.h"
#include "tools/parity/cases/reservations/base_top.h"
#include "tools/parity/cases/reservations/base_typical.h"
#include "tools/parity/cases/reservations/rvcase_cases.h"
#include "tools/parity/cases/reservations/seed_pool.h"
#include "tools/parity/cases/reservations/seed_top.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const rvcase_seed_names[5] = {"empty", "typical", "full", "pool", "top"};

bool rvcase_seed_log(rvcase_seed seed, core_str_t *log) {
    switch (seed) {
    case RVCASE_TYPICAL:
        *log = (core_str_t){(const char *)golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * RVCASE_SEED_RECORDS};
        return true;
    case RVCASE_FULL: *log = (core_str_t){(const char *)golden_seed_log, golden_seed_log_len}; return true;
    case RVCASE_POOL: *log = (core_str_t){(const char *)rvcase_seed_pool, rvcase_seed_pool_len}; return true;
    case RVCASE_TOP: *log = (core_str_t){(const char *)rvcase_seed_top, rvcase_seed_top_len}; return true;
    default: return false;
    }
}

bool rvcase_seed_base(rvcase_seed seed, core_str_t *dump) {
    switch (seed) {
    case RVCASE_EMPTY: *dump = (core_str_t){(const char *)rvcase_base_empty, rvcase_base_empty_len}; return true;
    case RVCASE_TYPICAL: *dump = (core_str_t){(const char *)rvcase_base_typical, rvcase_base_typical_len}; return true;
    case RVCASE_FULL: *dump = (core_str_t){(const char *)rvcase_base_full, rvcase_base_full_len}; return true;
    case RVCASE_POOL: *dump = (core_str_t){(const char *)rvcase_base_pool, rvcase_base_pool_len}; return true;
    case RVCASE_TOP: *dump = (core_str_t){(const char *)rvcase_base_top, rvcase_base_top_len}; return true;
    default: return false;
    }
}
