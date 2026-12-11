#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_NEW_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/money/mocase_bundle.h"
#include "tools/parity/cases/money/mocase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    MOCASE_NEW_FILES = 8,
    MOCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    MOCASE_NEW_STORE_BYTES = MOCASE_NEW_DATA_BYTES + 65536,
    MOCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    MOCASE_NEW_OK = 0,
    MOCASE_NEW_ARG,
    MOCASE_NEW_TEXT,
    MOCASE_NEW_FILES_FAILED,
    MOCASE_NEW_SEED,
    MOCASE_NEW_STOPPED,
    MOCASE_NEW_DUMP
} mocase_new_rc;

typedef struct mocase_new_work {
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
    char text_room[MOCASE_TEXT_BYTES];
    char transcript_room[MOCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[MOCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[MOCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[MOCASE_NEW_REPLAY_BYTES];
} mocase_new_work;

mocase_new_rc mocase_new_run(mocase_new_work *work, const mocase_def *def);
mocase_new_rc mocase_new_run_text(mocase_new_work *work, mocase_seed seed, core_str_t text);
mocase_block mocase_new_block(const mocase_new_work *work);
const char *mocase_new_rc_text(mocase_new_rc result);
bool mocase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
