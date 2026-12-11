#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/invoices/base_empty.h"
#include "tools/parity/cases/invoices/base_full.h"
#include "tools/parity/cases/invoices/base_typical.h"
#include "tools/parity/cases/invoices/ivcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const ivcase_seed_names[3] = {"empty", "typical", "full"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool ivcase_seed_log(ivcase_seed seed, core_str_t *log) {
    switch (seed) {
    case IVCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * IVCASE_SEED_RECORDS); return true;
    case IVCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {ivcase_base_empty, &ivcase_base_empty_len},
    {ivcase_base_typical, &ivcase_base_typical_len},
    {ivcase_base_full, &ivcase_base_full_len},
};

bool ivcase_seed_base(ivcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
