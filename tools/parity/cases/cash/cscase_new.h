#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_NEW_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/cash/cscase_bundle.h"
#include "tools/parity/cases/cash/cscase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    CSCASE_NEW_FILES = 8,
    CSCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    CSCASE_NEW_STORE_BYTES = CSCASE_NEW_DATA_BYTES + 65536,
    CSCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    CSCASE_NEW_OK = 0,
    CSCASE_NEW_ARG,
    CSCASE_NEW_TEXT,
    CSCASE_NEW_FILES_FAILED,
    CSCASE_NEW_SEED,
    CSCASE_NEW_STOPPED,
    CSCASE_NEW_DUMP
} cscase_new_rc;

typedef struct cscase_new_work {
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
    char text_room[CSCASE_TEXT_BYTES];
    char transcript_room[CSCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[CSCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[CSCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[CSCASE_NEW_REPLAY_BYTES];
} cscase_new_work;

cscase_new_rc cscase_new_run(cscase_new_work *work, const cscase_def *def);
cscase_new_rc cscase_new_run_text(cscase_new_work *work, cscase_seed seed, core_str_t text);
cscase_block cscase_new_block(const cscase_new_work *work);
const char *cscase_new_rc_text(cscase_new_rc result);
bool cscase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
