#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_NEW_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_NEW_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/notifications/ntcase_bundle.h"
#include "tools/parity/cases/notifications/ntcase_cases.h"
#include "tools/parity/new/parity_new.h"

enum {
    NTCASE_NEW_FILES = 8,
    NTCASE_NEW_DATA_BYTES = PARITY_NEW_KIT_DATA,
    NTCASE_NEW_STORE_BYTES = NTCASE_NEW_DATA_BYTES + 65536,
    NTCASE_NEW_REPLAY_BYTES = 9437184
};

typedef enum {
    NTCASE_NEW_OK = 0,
    NTCASE_NEW_ARG,
    NTCASE_NEW_TEXT,
    NTCASE_NEW_FILES_FAILED,
    NTCASE_NEW_SEED,
    NTCASE_NEW_STOPPED,
    NTCASE_NEW_DUMP
} ntcase_new_rc;

typedef struct ntcase_new_work {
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
    char text_room[NTCASE_TEXT_BYTES];
    char transcript_room[NTCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
    char dump_room[NTCASE_DUMP_BYTES];
    _Alignas(16) unsigned char files_store[NTCASE_NEW_STORE_BYTES];
    _Alignas(16) unsigned char replay_memory[NTCASE_NEW_REPLAY_BYTES];
} ntcase_new_work;

ntcase_new_rc ntcase_new_run(ntcase_new_work *work, const ntcase_def *def);
ntcase_new_rc ntcase_new_run_text(ntcase_new_work *work, ntcase_seed seed, core_str_t text);
ntcase_block ntcase_new_block(const ntcase_new_work *work);
const char *ntcase_new_rc_text(ntcase_new_rc result);
bool ntcase_new_seed(parity_new_runner *runner, core_str_t log);

#endif
