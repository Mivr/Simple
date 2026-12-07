#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/pos/base_empty.h"
#include "tools/parity/cases/pos/base_full.h"
#include "tools/parity/cases/pos/base_bulk.h"
#include "tools/parity/cases/pos/base_menu.h"
#include "tools/parity/cases/pos/base_typical.h"
#include "tools/parity/cases/pos/seed_bulk.h"
#include "tools/parity/cases/pos/seed_menu.h"
#include "tools/parity/cases/pos/pscase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const pscase_seed_names[5] = {"empty", "typical", "full", "menu", "bulk"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool pscase_seed_log(pscase_seed seed, core_str_t *log) {
    switch (seed) {
    case PSCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * PSCASE_SEED_RECORDS); return true;
    case PSCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case PSCASE_MENU: *log = bytes_of(pscase_seed_menu, pscase_seed_menu_len); return true;
    case PSCASE_BULK: *log = bytes_of(pscase_seed_bulk, pscase_seed_bulk_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {pscase_base_empty, &pscase_base_empty_len},   {pscase_base_typical, &pscase_base_typical_len},
    {pscase_base_full, &pscase_base_full_len},     {pscase_base_menu, &pscase_base_menu_len},
    {pscase_base_bulk, &pscase_base_bulk_len},
};

bool pscase_seed_base(pscase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
