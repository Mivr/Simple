#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/feedback/base_empty.h"
#include "tools/parity/cases/feedback/base_full.h"
#include "tools/parity/cases/feedback/base_typical.h"
#include "tools/parity/cases/feedback/fbcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const fbcase_seed_names[3] = {"empty", "typical", "full"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool fbcase_seed_log(fbcase_seed seed, core_str_t *log) {
    switch (seed) {
    case FBCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * FBCASE_SEED_RECORDS); return true;
    case FBCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {fbcase_base_empty, &fbcase_base_empty_len},
    {fbcase_base_typical, &fbcase_base_typical_len},
    {fbcase_base_full, &fbcase_base_full_len},
};

bool fbcase_seed_base(fbcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
