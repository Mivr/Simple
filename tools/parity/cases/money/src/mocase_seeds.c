#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/money/base_empty.h"
#include "tools/parity/cases/money/base_full.h"
#include "tools/parity/cases/money/base_crowd.h"
#include "tools/parity/cases/money/base_running.h"
#include "tools/parity/cases/money/base_unmarked.h"
#include "tools/parity/cases/money/base_week.h"
#include "tools/parity/cases/money/base_typical.h"
#include "tools/parity/cases/money/seed_crowd.h"
#include "tools/parity/cases/money/seed_running.h"
#include "tools/parity/cases/money/seed_unmarked.h"
#include "tools/parity/cases/money/seed_week.h"
#include "tools/parity/cases/money/mocase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const mocase_seed_names[7] = {"empty", "typical", "full", "week", "running", "unmarked", "crowd"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
    size_t limit;
} logs[] = {
    {NULL, NULL, 0},
    {golden_seed_log, &golden_seed_log_len, LOG_HEADER_BYTES + LOG_RECORD_BYTES * MOCASE_SEED_RECORDS},
    {golden_seed_log, &golden_seed_log_len, 0},
    {mocase_seed_week, &mocase_seed_week_len, 0},
    {mocase_seed_running, &mocase_seed_running_len, 0},
    {mocase_seed_unmarked, &mocase_seed_unmarked_len, 0},
    {mocase_seed_crowd, &mocase_seed_crowd_len, 0},
};

bool mocase_seed_log(mocase_seed seed, core_str_t *log) {
    if ((int)seed <= 0 || (size_t)seed >= sizeof logs / sizeof logs[0]) {
        return false;
    }
    *log = bytes_of(logs[seed].bytes, logs[seed].limit != 0 ? logs[seed].limit : *logs[seed].length);
    return true;
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {mocase_base_empty, &mocase_base_empty_len},   {mocase_base_typical, &mocase_base_typical_len},
    {mocase_base_full, &mocase_base_full_len},     {mocase_base_week, &mocase_base_week_len},
    {mocase_base_running, &mocase_base_running_len}, {mocase_base_unmarked, &mocase_base_unmarked_len},
    {mocase_base_crowd, &mocase_base_crowd_len},
};

bool mocase_seed_base(mocase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
