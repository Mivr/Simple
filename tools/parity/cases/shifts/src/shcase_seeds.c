#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/shifts/base_empty.h"
#include "tools/parity/cases/shifts/base_full.h"
#include "tools/parity/cases/shifts/base_gone.h"
#include "tools/parity/cases/shifts/base_orphan.h"
#include "tools/parity/cases/shifts/base_scene.h"
#include "tools/parity/cases/shifts/base_typical.h"
#include "tools/parity/cases/shifts/seed_gone.h"
#include "tools/parity/cases/shifts/seed_orphan.h"
#include "tools/parity/cases/shifts/seed_scene.h"
#include "tools/parity/cases/shifts/shcase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const shcase_seed_names[6] = {"empty", "typical", "full", "scene", "orphan", "gone"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool shcase_seed_log(shcase_seed seed, core_str_t *log) {
    switch (seed) {
    case SHCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * SHCASE_SEED_RECORDS); return true;
    case SHCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case SHCASE_SCENE: *log = bytes_of(shcase_seed_scene, shcase_seed_scene_len); return true;
    case SHCASE_ORPHAN: *log = bytes_of(shcase_seed_orphan, shcase_seed_orphan_len); return true;
    case SHCASE_GONE: *log = bytes_of(shcase_seed_gone, shcase_seed_gone_len); return true;
    default: return false;
    }
}

bool shcase_seed_base(shcase_seed seed, core_str_t *dump) {
    switch (seed) {
    case SHCASE_EMPTY: *dump = bytes_of(shcase_base_empty, shcase_base_empty_len); return true;
    case SHCASE_TYPICAL: *dump = bytes_of(shcase_base_typical, shcase_base_typical_len); return true;
    case SHCASE_FULL: *dump = bytes_of(shcase_base_full, shcase_base_full_len); return true;
    case SHCASE_SCENE: *dump = bytes_of(shcase_base_scene, shcase_base_scene_len); return true;
    case SHCASE_ORPHAN: *dump = bytes_of(shcase_base_orphan, shcase_base_orphan_len); return true;
    case SHCASE_GONE: *dump = bytes_of(shcase_base_gone, shcase_base_gone_len); return true;
    default: return false;
    }
}
