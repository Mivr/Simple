#ifndef TOOLS_PARITY_CASES_VIVA_VVCASE_NEW_H
#define TOOLS_PARITY_CASES_VIVA_VVCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/viva/vvcase.h"
#include "tools/parity/cases/viva/vvcase_scan.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    VVCASE_NEW_FILES = 8,
    VVCASE_NEW_STORE_BYTES = PARITY_NEW_KIT_DATA + 65536,
    VVCASE_NEW_REPLAY_BYTES = 9437184,
    VVCASE_KEY_BYTES = 64
};

typedef enum {
    VVCASE_NEW_OK = 0,
    VVCASE_NEW_ARG,
    VVCASE_NEW_TEXT,
    VVCASE_NEW_FILES_FAILED,
    VVCASE_NEW_STOPPED,
    VVCASE_NEW_DUMP
} vvcase_new_rc;

typedef struct vvcase_new_work {
    parity_new_runner runner;
    parity_new_rc run_result;
    simfs_t files;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    dump_new_work dump_work;
    vvcase_scan scan;
    unsigned char *store;
    size_t store_bytes;
    size_t disk_bytes;
    char transcript_room[VVCASE_TRANSCRIPT_BYTES];
    char exchange_room[VVCASE_EXCHANGE_BYTES];
    char dump_room[VVCASE_DUMP_BYTES];
    char why_room[1024];
    _Alignas(16) unsigned char files_store[VVCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char blob_store[PARITY_NEW_BLOB_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[VVCASE_NEW_REPLAY_BYTES];
} vvcase_new_work;

typedef struct vvcase_crash_at {
    const char *operation;
    uint64_t die_at;
} vvcase_crash_at;

vvcase_new_rc vvcase_new_run(vvcase_new_work *work, const vvcase_def *def);
vvcase_new_rc vvcase_new_crash(vvcase_new_work *work, const vvcase_def *def, const vvcase_crash_at *crash_at);
vvcase_block vvcase_new_block(const vvcase_new_work *work);
vvcase_scan_rc vvcase_new_scan(vvcase_new_work *work, bool lake);
uint64_t vvcase_new_file_bytes(vvcase_new_work *work);
const char *vvcase_new_rc_text(vvcase_new_rc result);

#endif
