#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_NEW_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/bank/bkcase_bundle.h"
#include "tools/parity/cases/bank/bkcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    BKCASE_NEW_FILES = 8,
    BKCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    BKCASE_NEW_STORE_BYTES = BKCASE_NEW_DATA_BYTES + 65536,
    BKCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    BKCASE_NEW_OK = 0,
    BKCASE_NEW_ARG,
    BKCASE_NEW_TEXT,
    BKCASE_NEW_FILES_FAILED,
    BKCASE_NEW_SEED,
    BKCASE_NEW_STOPPED,
    BKCASE_NEW_DUMP
} bkcase_new_rc;

typedef struct bkcase_new_work {
    parity_new_runner runner;
    parity_new_rc run_result;
    simfs_t files;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    dump_new_work dump_work;
    size_t dump_length;
    size_t initial_lines;
    bool dump_overflow;
    char text_room[BKCASE_TEXT_BYTES];
    char transcript_room[BKCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[BKCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[BKCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[BKCASE_NEW_REPLAY_BYTES];
} bkcase_new_work;

bkcase_new_rc bkcase_new_run(bkcase_new_work *work, const bkcase_def *def);
bkcase_new_rc bkcase_new_run_text(bkcase_new_work *work, bkcase_seed seed, core_str_t text);
bkcase_block bkcase_new_block(const bkcase_new_work *work);
const char *bkcase_new_rc_text(bkcase_new_rc result);
bool bkcase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
