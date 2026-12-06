#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_NEW_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/labour/lbcase_bundle.h"
#include "tools/parity/cases/labour/lbcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    LBCASE_NEW_FILES = 8,
    LBCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    LBCASE_NEW_STORE_BYTES = LBCASE_NEW_DATA_BYTES + 65536,
    LBCASE_NEW_OLD_FILES = 2,
    LBCASE_NEW_OLD_DATA_BYTES = 2097152,
    LBCASE_NEW_OLD_STORE_BYTES = LBCASE_NEW_OLD_DATA_BYTES + 65536,
    LBCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum lbcase_new_rc {
    LBCASE_NEW_OK = 0,
    LBCASE_NEW_ARG,
    LBCASE_NEW_TEXT,
    LBCASE_NEW_FILES_FAILED,
    LBCASE_NEW_SEED,
    LBCASE_NEW_STOPPED,
    LBCASE_NEW_DUMP
} lbcase_new_rc;

typedef struct lbcase_new_work {
    parity_new_runner runner;
    simfs_t files;
    simfs_t old_files;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    dump_new_work dump_work;
    size_t dump_length;
    size_t initial_lines;
    bool dump_overflow;
    char text_room[LBCASE_TEXT_BYTES];
    char transcript_room[LBCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[LBCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[LBCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[LBCASE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[LBCASE_NEW_REPLAY_BYTES];
} lbcase_new_work;

lbcase_new_rc lbcase_new_run(lbcase_new_work *work, const lbcase_def *def);
lbcase_new_rc lbcase_new_run_text(lbcase_new_work *work, lbcase_seed seed, core_str_t text);
lbcase_block lbcase_new_block(const lbcase_new_work *work);
const char *lbcase_new_rc_text(lbcase_new_rc result);

#endif
