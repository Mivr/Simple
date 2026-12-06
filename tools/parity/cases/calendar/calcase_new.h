#ifndef TOOLS_PARITY_CASES_CALCASE_CALCASE_NEW_H
#define TOOLS_PARITY_CASES_CALCASE_CALCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/calendar/calcase_bundle.h"
#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    CALCASE_NEW_FILES = 8,
    CALCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    CALCASE_NEW_STORE_BYTES = CALCASE_NEW_DATA_BYTES + 65536,
    CALCASE_NEW_OLD_FILES = 2,
    CALCASE_NEW_OLD_DATA_BYTES = 1048576,
    CALCASE_NEW_OLD_STORE_BYTES = CALCASE_NEW_OLD_DATA_BYTES + 65536,
    CALCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum calcase_new_rc {
    CALCASE_NEW_OK = 0,
    CALCASE_NEW_ARG,
    CALCASE_NEW_TEXT,
    CALCASE_NEW_FILES_FAILED,
    CALCASE_NEW_SEED,
    CALCASE_NEW_STOPPED,
    CALCASE_NEW_DUMP
} calcase_new_rc;

typedef struct calcase_new_work {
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
    char text_room[CALCASE_CASE_TEXT_BYTES];
    char transcript_room[CALCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[CALCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[CALCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[CALCASE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[CALCASE_NEW_REPLAY_BYTES];
} calcase_new_work;

calcase_new_rc calcase_new_run(calcase_new_work *work, const calcase_case_def *def);
calcase_block calcase_new_block(const calcase_new_work *work);
const char *calcase_new_rc_text(calcase_new_rc result);

#endif
