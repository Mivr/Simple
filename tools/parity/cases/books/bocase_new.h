#ifndef TOOLS_PARITY_CASES_BOOKS_BOCASE_NEW_H
#define TOOLS_PARITY_CASES_BOOKS_BOCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/books/bocase_bundle.h"
#include "tools/parity/cases/books/bocase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    BOCASE_NEW_FILES = 8,
    BOCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    BOCASE_NEW_STORE_BYTES = BOCASE_NEW_DATA_BYTES + 65536,
    BOCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    BOCASE_NEW_OK = 0,
    BOCASE_NEW_ARG,
    BOCASE_NEW_TEXT,
    BOCASE_NEW_FILES_FAILED,
    BOCASE_NEW_SEED,
    BOCASE_NEW_STOPPED,
    BOCASE_NEW_DUMP
} bocase_new_rc;

typedef struct bocase_new_work {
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
    char text_room[BOCASE_TEXT_BYTES];
    char transcript_room[BOCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[BOCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[BOCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[BOCASE_NEW_REPLAY_BYTES];
} bocase_new_work;

bocase_new_rc bocase_new_run(bocase_new_work *work, const bocase_def *def);
bocase_new_rc bocase_new_run_text(bocase_new_work *work, bocase_seed seed, core_str_t text);
bocase_block bocase_new_block(const bocase_new_work *work);
const char *bocase_new_rc_text(bocase_new_rc result);
bool bocase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
