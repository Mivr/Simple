#ifndef TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_NEW_H
#define TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/reservations/rvcase_bundle.h"
#include "tools/parity/cases/reservations/rvcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    RVCASE_NEW_FILES = 8,
    RVCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    RVCASE_NEW_STORE_BYTES = RVCASE_NEW_DATA_BYTES + 65536,
    RVCASE_NEW_OLD_FILES = 2,
    RVCASE_NEW_OLD_DATA_BYTES = 2097152,
    RVCASE_NEW_OLD_STORE_BYTES = RVCASE_NEW_OLD_DATA_BYTES + 65536,
    RVCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum rvcase_new_rc {
    RVCASE_NEW_OK = 0,
    RVCASE_NEW_ARG,
    RVCASE_NEW_TEXT,
    RVCASE_NEW_FILES_FAILED,
    RVCASE_NEW_SEED,
    RVCASE_NEW_STOPPED,
    RVCASE_NEW_DUMP
} rvcase_new_rc;

typedef struct rvcase_new_work {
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
    char text_room[RVCASE_TEXT_BYTES];
    char transcript_room[RVCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[RVCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[RVCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char old_store[RVCASE_NEW_OLD_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[RVCASE_NEW_REPLAY_BYTES];
} rvcase_new_work;

rvcase_new_rc rvcase_new_run(rvcase_new_work *work, const rvcase_def *def);
rvcase_new_rc rvcase_new_run_text(rvcase_new_work *work, rvcase_seed seed, core_str_t text);
rvcase_block rvcase_new_block(const rvcase_new_work *work);
const char *rvcase_new_rc_text(rvcase_new_rc result);

#endif
