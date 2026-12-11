#ifndef TOOLS_PARITY_CASES_SYNC_SYCASE_NEW_H
#define TOOLS_PARITY_CASES_SYNC_SYCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/sync/sycase.h"
#include "tools/parity/cases/sync/sycase_scan.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/outside/parity_outside.h"

enum {
    SYCASE_NEW_FILES = 8,
    SYCASE_NEW_STORE_BYTES = PARITY_NEW_KIT_DATA + 65536,
    SYCASE_NEW_REPLAY_BYTES = 9437184,
    SYCASE_KEY_BYTES = 64
};

typedef enum {
    SYCASE_NEW_OK = 0,
    SYCASE_NEW_ARG,
    SYCASE_NEW_TEXT,
    SYCASE_NEW_FILES_FAILED,
    SYCASE_NEW_STOPPED,
    SYCASE_NEW_DUMP
} sycase_new_rc;

typedef struct sycase_new_work {
    parity_new_runner runner;
    parity_new_rc run_result;
    simfs_t files;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    dump_new_work dump_work;
    sycase_scan scan;
    unsigned char *store;
    size_t store_bytes;
    size_t disk_bytes;
    char transcript_room[SYCASE_TRANSCRIPT_BYTES];
    char exchange_room[SYCASE_EXCHANGE_BYTES];
    char dump_room[SYCASE_DUMP_BYTES];
    char why_room[1024];
    _Alignas(16) unsigned char files_store[SYCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char blob_store[PARITY_NEW_BLOB_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[SYCASE_NEW_REPLAY_BYTES];
} sycase_new_work;

sycase_new_rc sycase_new_run(sycase_new_work *work, const sycase_def *def);
sycase_block sycase_new_block(const sycase_new_work *work);
sycase_scan_rc sycase_new_scan(sycase_new_work *work, bool lake);
const char *sycase_new_rc_text(sycase_new_rc result);

#endif
