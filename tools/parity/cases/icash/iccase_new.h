#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_NEW_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/icash/iccase.h"
#include "tools/parity/cases/icash/iccase_scan.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    ICCASE_NEW_FILES = 8,
    ICCASE_NEW_STORE_BYTES = PARITY_NEW_KIT_DATA + 65536,
    ICCASE_NEW_REPLAY_BYTES = 9437184,
    ICCASE_KEY_BYTES = 64
};

typedef enum {
    ICCASE_NEW_OK = 0,
    ICCASE_NEW_ARG,
    ICCASE_NEW_TEXT,
    ICCASE_NEW_FILES_FAILED,
    ICCASE_NEW_STOPPED,
    ICCASE_NEW_DUMP,
    ICCASE_NEW_SEED
} iccase_new_rc;

typedef struct iccase_new_work {
    parity_new_runner runner;
    parity_new_rc run_result;
    simfs_t files;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    dump_new_work dump_work;
    iccase_scan scan;
    unsigned char *store;
    size_t store_bytes;
    size_t disk_bytes;
    char transcript_room[ICCASE_TRANSCRIPT_BYTES];
    char exchange_room[ICCASE_EXCHANGE_BYTES];
    char dump_room[ICCASE_DUMP_BYTES];
    char why_room[1024];
    _Alignas(16) unsigned char files_store[ICCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char blob_store[PARITY_NEW_BLOB_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[ICCASE_NEW_REPLAY_BYTES];
} iccase_new_work;

typedef struct iccase_crash_at {
    const char *operation;
    uint64_t die_at;
} iccase_crash_at;

iccase_new_rc iccase_new_run(iccase_new_work *work, const iccase_def *def);
iccase_new_rc iccase_new_crash(iccase_new_work *work, const iccase_def *def, const iccase_crash_at *crash_at);
bool iccase_new_seed(parity_new_runner *runner, core_str_t log);
iccase_new_rc iccase_new_converted(iccase_new_work *work, const iccase_def *def, core_str_t old_log);
iccase_block iccase_new_block(const iccase_new_work *work);
iccase_scan_rc iccase_new_scan(iccase_new_work *work, bool lake);
uint64_t iccase_new_file_bytes(iccase_new_work *work);
const char *iccase_new_rc_text(iccase_new_rc result);

#endif
