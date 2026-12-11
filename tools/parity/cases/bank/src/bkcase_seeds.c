#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/bank/base_empty.h"
#include "tools/parity/cases/bank/base_bare.h"
#include "tools/parity/cases/bank/base_full.h"
#include "tools/parity/cases/bank/base_many.h"
#include "tools/parity/cases/bank/base_story.h"
#include "tools/parity/cases/bank/base_typical.h"
#include "tools/parity/cases/bank/seed_bare.h"
#include "tools/parity/cases/bank/seed_many.h"
#include "tools/parity/cases/bank/seed_story.h"
#include "tools/parity/cases/bank/bkcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const bkcase_seed_names[6] = {"empty", "typical", "full", "story", "bare", "many"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool bkcase_seed_log(bkcase_seed seed, core_str_t *log) {
    switch (seed) {
    case BKCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * BKCASE_SEED_RECORDS); return true;
    case BKCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case BKCASE_STORY: *log = bytes_of(bkcase_seed_story, bkcase_seed_story_len); return true;
    case BKCASE_BARE: *log = bytes_of(bkcase_seed_bare, bkcase_seed_bare_len); return true;
    case BKCASE_MANY: *log = bytes_of(bkcase_seed_many, bkcase_seed_many_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {bkcase_base_empty, &bkcase_base_empty_len},   {bkcase_base_typical, &bkcase_base_typical_len},
    {bkcase_base_full, &bkcase_base_full_len},     {bkcase_base_story, &bkcase_base_story_len},
    {bkcase_base_bare, &bkcase_base_bare_len},
    {bkcase_base_many, &bkcase_base_many_len},
};

bool bkcase_seed_base(bkcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
