#ifndef TOOLS_PARITY_CASES_D1_D1CASE_NEW_H
#define TOOLS_PARITY_CASES_D1_D1CASE_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/d1/d1case.h"
#include "tools/parity/cases/d1/d1case_scan.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    D1CASE_NEW_FILES = 8,
    D1CASE_NEW_STORE_BYTES = PARITY_NEW_KIT_DATA + 65536,
    D1CASE_NEW_REPLAY_BYTES = 9437184,
    D1CASE_KEY_BYTES = 64
};

typedef enum {
    D1CASE_NEW_OK = 0,
    D1CASE_NEW_ARG,
    D1CASE_NEW_TEXT,
    D1CASE_NEW_FILES_FAILED,
    D1CASE_NEW_STOPPED,
    D1CASE_NEW_DUMP
} d1case_new_rc;

typedef struct d1case_new_work {
    parity_new_runner runner;
    parity_new_rc run_result;
    simfs_t files;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    dump_new_work dump_work;
    d1case_scan scan;
    unsigned char *store;
    size_t store_bytes;
    size_t disk_bytes;
    char transcript_room[D1CASE_TRANSCRIPT_BYTES];
    char exchange_room[D1CASE_EXCHANGE_BYTES];
    char dump_room[D1CASE_DUMP_BYTES];
    char why_room[1024];
    _Alignas(16) unsigned char files_store[D1CASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char blob_store[PARITY_NEW_BLOB_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[D1CASE_NEW_REPLAY_BYTES];
} d1case_new_work;

typedef struct d1case_crash_at {
    const char *operation;
    uint64_t die_at;
} d1case_crash_at;

d1case_new_rc d1case_new_run(d1case_new_work *work, const d1case_def *def);
d1case_new_rc d1case_new_crash(d1case_new_work *work, const d1case_def *def, const d1case_crash_at *crash_at);
d1case_block d1case_new_block(const d1case_new_work *work);
d1case_scan_rc d1case_new_scan(d1case_new_work *work, bool lake);
uint64_t d1case_new_file_bytes(d1case_new_work *work);
const char *d1case_new_rc_text(d1case_new_rc result);

#endif
