#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/labour/base_empty.h"
#include "tools/parity/cases/labour/base_full.h"
#include "tools/parity/cases/labour/base_busy.h"
#include "tools/parity/cases/labour/base_scene.h"
#include "tools/parity/cases/labour/base_typical.h"
#include "tools/parity/cases/labour/seed_busy.h"
#include "tools/parity/cases/labour/seed_scene.h"
#include "tools/parity/cases/labour/lbcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const lbcase_seed_names[5] = {"empty", "typical", "full", "scene", "busy"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool lbcase_seed_log(lbcase_seed seed, core_str_t *log) {
    switch (seed) {
    case LBCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * LBCASE_SEED_RECORDS); return true;
    case LBCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case LBCASE_SCENE: *log = bytes_of(lbcase_seed_scene, lbcase_seed_scene_len); return true;
    case LBCASE_BUSY: *log = bytes_of(lbcase_seed_busy, lbcase_seed_busy_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {lbcase_base_empty, &lbcase_base_empty_len},   {lbcase_base_typical, &lbcase_base_typical_len},
    {lbcase_base_full, &lbcase_base_full_len},     {lbcase_base_scene, &lbcase_base_scene_len},
    {lbcase_base_busy, &lbcase_base_busy_len},
};

bool lbcase_seed_base(lbcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
