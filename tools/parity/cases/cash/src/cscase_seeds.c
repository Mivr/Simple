#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/cash/base_empty.h"
#include "tools/parity/cases/cash/base_full.h"
#include "tools/parity/cases/cash/base_ledger.h"
#include "tools/parity/cases/cash/base_typical.h"
#include "tools/parity/cases/cash/seed_ledger.h"
#include "tools/parity/cases/cash/cscase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const cscase_seed_names[4] = {"empty", "typical", "full", "ledger"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool cscase_seed_log(cscase_seed seed, core_str_t *log) {
    switch (seed) {
    case CSCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * CSCASE_SEED_RECORDS); return true;
    case CSCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case CSCASE_LEDGER: *log = bytes_of(cscase_seed_ledger, cscase_seed_ledger_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {cscase_base_empty, &cscase_base_empty_len},
    {cscase_base_typical, &cscase_base_typical_len},
    {cscase_base_full, &cscase_base_full_len},
    {cscase_base_ledger, &cscase_base_ledger_len},
};

bool cscase_seed_base(cscase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
