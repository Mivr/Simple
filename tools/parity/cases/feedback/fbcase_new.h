#ifndef TOOLS_PARITY_CASES_FEEDBACK_FBCASE_NEW_H
#define TOOLS_PARITY_CASES_FEEDBACK_FBCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/feedback/fbcase_bundle.h"
#include "tools/parity/cases/feedback/fbcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    FBCASE_NEW_FILES = 8,
    FBCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    FBCASE_NEW_STORE_BYTES = FBCASE_NEW_DATA_BYTES + 65536,
    FBCASE_NEW_OLD_FILES = 2,
    FBCASE_NEW_OLD_DATA_BYTES = 2097152,
    FBCASE_NEW_OLD_STORE_BYTES = FBCASE_NEW_OLD_DATA_BYTES + 65536,
    FBCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum fbcase_new_rc {
    FBCASE_NEW_OK = 0,
    FBCASE_NEW_ARG,
    FBCASE_NEW_TEXT,
    FBCASE_NEW_FILES_FAILED,
    FBCASE_NEW_SEED,
    FBCASE_NEW_STOPPED,
    FBCASE_NEW_DUMP
} fbcase_new_rc;

typedef struct fbcase_new_work {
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
    char text_room[FBCASE_TEXT_BYTES];
    char transcript_room[FBCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[FBCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[FBCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[FBCASE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[FBCASE_NEW_REPLAY_BYTES];
} fbcase_new_work;

fbcase_new_rc fbcase_new_run(fbcase_new_work *work, const fbcase_def *def);
fbcase_new_rc fbcase_new_run_text(fbcase_new_work *work, fbcase_seed seed, core_str_t text);
fbcase_block fbcase_new_block(const fbcase_new_work *work);
const char *fbcase_new_rc_text(fbcase_new_rc result);

#endif
