#ifndef TOOLS_PARITY_CASES_POS_PSCASE_NEW_H
#define TOOLS_PARITY_CASES_POS_PSCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/pos/pscase_bundle.h"
#include "tools/parity/cases/pos/pscase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    PSCASE_NEW_FILES = 8,
    PSCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    PSCASE_NEW_STORE_BYTES = PSCASE_NEW_DATA_BYTES + 65536,
    PSCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    PSCASE_NEW_OK = 0,
    PSCASE_NEW_ARG,
    PSCASE_NEW_TEXT,
    PSCASE_NEW_FILES_FAILED,
    PSCASE_NEW_SEED,
    PSCASE_NEW_STOPPED,
    PSCASE_NEW_DUMP
} pscase_new_rc;

typedef struct pscase_new_work {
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
    char text_room[PSCASE_TEXT_BYTES];
    char transcript_room[PSCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[PSCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[PSCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[PSCASE_NEW_REPLAY_BYTES];
} pscase_new_work;

pscase_new_rc pscase_new_run(pscase_new_work *work, const pscase_def *def);
pscase_new_rc pscase_new_run_text(pscase_new_work *work, pscase_seed seed, core_str_t text);
pscase_block pscase_new_block(const pscase_new_work *work);
const char *pscase_new_rc_text(pscase_new_rc result);
bool pscase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
