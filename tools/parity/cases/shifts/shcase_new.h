#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_NEW_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/shifts/shcase_bundle.h"
#include "tools/parity/cases/shifts/shcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    SHCASE_NEW_FILES = 8,
    SHCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    SHCASE_NEW_STORE_BYTES = SHCASE_NEW_DATA_BYTES + 65536,
    SHCASE_NEW_OLD_FILES = 2,
    SHCASE_NEW_OLD_DATA_BYTES = 2097152,
    SHCASE_NEW_OLD_STORE_BYTES = SHCASE_NEW_OLD_DATA_BYTES + 65536,
    SHCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum shcase_new_rc {
    SHCASE_NEW_OK = 0,
    SHCASE_NEW_ARG,
    SHCASE_NEW_TEXT,
    SHCASE_NEW_FILES_FAILED,
    SHCASE_NEW_SEED,
    SHCASE_NEW_STOPPED,
    SHCASE_NEW_DUMP
} shcase_new_rc;

typedef struct shcase_new_work {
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
    char text_room[SHCASE_TEXT_BYTES];
    char transcript_room[SHCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[SHCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[SHCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[SHCASE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[SHCASE_NEW_REPLAY_BYTES];
} shcase_new_work;

shcase_new_rc shcase_new_run(shcase_new_work *work, const shcase_def *def);
shcase_new_rc shcase_new_run_text(shcase_new_work *work, shcase_seed seed, core_str_t text);
shcase_block shcase_new_block(const shcase_new_work *work);
const char *shcase_new_rc_text(shcase_new_rc result);

#endif
