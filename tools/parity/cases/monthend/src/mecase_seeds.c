#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/monthend/base_empty.h"
#include "tools/parity/cases/monthend/base_full.h"
#include "tools/parity/cases/monthend/base_ledger.h"
#include "tools/parity/cases/monthend/base_typical.h"
#include "tools/parity/cases/monthend/seed_ledger.h"
#include "tools/parity/cases/monthend/mecase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const mecase_seed_names[4] = {"empty", "typical", "full", "ledger"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool mecase_seed_log(mecase_seed seed, core_str_t *log) {
    switch (seed) {
    case MECASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * MECASE_SEED_RECORDS); return true;
    case MECASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case MECASE_LEDGER: *log = bytes_of(mecase_seed_ledger, mecase_seed_ledger_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {mecase_base_empty, &mecase_base_empty_len},
    {mecase_base_typical, &mecase_base_typical_len},
    {mecase_base_full, &mecase_base_full_len},
    {mecase_base_ledger, &mecase_base_ledger_len},
};

bool mecase_seed_base(mecase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
