#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/notifications/base_empty.h"
#include "tools/parity/cases/notifications/base_full.h"
#include "tools/parity/cases/notifications/base_many.h"
#include "tools/parity/cases/notifications/base_story.h"
#include "tools/parity/cases/notifications/base_typical.h"
#include "tools/parity/cases/notifications/seed_many.h"
#include "tools/parity/cases/notifications/seed_story.h"
#include "tools/parity/cases/notifications/ntcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const ntcase_seed_names[5] = {"empty", "typical", "full", "story", "many"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool ntcase_seed_log(ntcase_seed seed, core_str_t *log) {
    switch (seed) {
    case NTCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * NTCASE_SEED_RECORDS); return true;
    case NTCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case NTCASE_STORY: *log = bytes_of(ntcase_seed_story, ntcase_seed_story_len); return true;
    case NTCASE_MANY: *log = bytes_of(ntcase_seed_many, ntcase_seed_many_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {ntcase_base_empty, &ntcase_base_empty_len},   {ntcase_base_typical, &ntcase_base_typical_len},
    {ntcase_base_full, &ntcase_base_full_len},     {ntcase_base_story, &ntcase_base_story_len},
    {ntcase_base_many, &ntcase_base_many_len},
};

bool ntcase_seed_base(ntcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
