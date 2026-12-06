#ifndef TOOLS_PARITY_CASES_PEOPLE_PEOPLE_NEW_H
#define TOOLS_PARITY_CASES_PEOPLE_PEOPLE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/people/people_bundle.h"
#include "tools/parity/cases/people/people_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    PEOPLE_NEW_FILES = 8,
    PEOPLE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    PEOPLE_NEW_STORE_BYTES = PEOPLE_NEW_DATA_BYTES + 65536,
    PEOPLE_NEW_OLD_FILES = 2,
    PEOPLE_NEW_OLD_DATA_BYTES = 1048576,
    PEOPLE_NEW_OLD_STORE_BYTES = PEOPLE_NEW_OLD_DATA_BYTES + 65536,
    PEOPLE_NEW_REPLAY_BYTES = 9437184
};

typedef enum people_new_rc {
    PEOPLE_NEW_OK = 0,
    PEOPLE_NEW_ARG,
    PEOPLE_NEW_TEXT,
    PEOPLE_NEW_FILES_FAILED,
    PEOPLE_NEW_SEED,
    PEOPLE_NEW_STOPPED,
    PEOPLE_NEW_DUMP
} people_new_rc;

typedef struct people_new_work {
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
    char text_room[PEOPLE_CASE_TEXT_BYTES];
    char transcript_room[PEOPLE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[PEOPLE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[PEOPLE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[PEOPLE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[PEOPLE_NEW_REPLAY_BYTES];
} people_new_work;

people_new_rc people_new_run(people_new_work *work, const people_case_def *def);
people_block people_new_block(const people_new_work *work);
const char *people_new_rc_text(people_new_rc result);

#endif
