#ifndef TOOLS_PARITY_CASES_INVOICES_IVCASE_NEW_H
#define TOOLS_PARITY_CASES_INVOICES_IVCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/invoices/ivcase_bundle.h"
#include "tools/parity/cases/invoices/ivcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    IVCASE_NEW_FILES = 8,
    IVCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    IVCASE_NEW_STORE_BYTES = IVCASE_NEW_DATA_BYTES + 65536,
    IVCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    IVCASE_NEW_OK = 0,
    IVCASE_NEW_ARG,
    IVCASE_NEW_TEXT,
    IVCASE_NEW_FILES_FAILED,
    IVCASE_NEW_SEED,
    IVCASE_NEW_STOPPED,
    IVCASE_NEW_DUMP
} ivcase_new_rc;

typedef struct ivcase_new_work {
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
    char text_room[IVCASE_TEXT_BYTES];
    char transcript_room[IVCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[IVCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[IVCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[IVCASE_NEW_REPLAY_BYTES];
} ivcase_new_work;

ivcase_new_rc ivcase_new_run(ivcase_new_work *work, const ivcase_def *def);
ivcase_new_rc ivcase_new_run_text(ivcase_new_work *work, ivcase_seed seed, core_str_t text);
ivcase_block ivcase_new_block(const ivcase_new_work *work);
const char *ivcase_new_rc_text(ivcase_new_rc result);
bool ivcase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
