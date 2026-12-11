#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_NEW_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/monthend/mecase_bundle.h"
#include "tools/parity/cases/monthend/mecase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    MECASE_NEW_FILES = 8,
    MECASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    MECASE_NEW_STORE_BYTES = MECASE_NEW_DATA_BYTES + 65536,
    MECASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    MECASE_NEW_OK = 0,
    MECASE_NEW_ARG,
    MECASE_NEW_TEXT,
    MECASE_NEW_FILES_FAILED,
    MECASE_NEW_SEED,
    MECASE_NEW_STOPPED,
    MECASE_NEW_DUMP
} mecase_new_rc;

typedef struct mecase_new_work {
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
    char text_room[MECASE_TEXT_BYTES];
    char transcript_room[MECASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[MECASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[MECASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[MECASE_NEW_REPLAY_BYTES];
} mecase_new_work;

mecase_new_rc mecase_new_run(mecase_new_work *work, const mecase_def *def);
mecase_new_rc mecase_new_run_text(mecase_new_work *work, mecase_seed seed, core_str_t text);
mecase_block mecase_new_block(const mecase_new_work *work);
const char *mecase_new_rc_text(mecase_new_rc result);
bool mecase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
