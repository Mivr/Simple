#ifndef TOOLS_PARITY_CASES_SYNC_SYCASE_OLD_H
#define TOOLS_PARITY_CASES_SYNC_SYCASE_OLD_H

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/sync/sycase.h"
#include "tools/parity/outside/parity_outside.h"

typedef enum {
    SYCASE_OLD_OK = 0,
    SYCASE_OLD_ARG,
    SYCASE_OLD_TEXT,
    SYCASE_OLD_FILES,
    SYCASE_OLD_STOPPED,
    SYCASE_OLD_DUMP
} sycase_old_rc;

typedef struct sycase_old_work {
    golden_old_work golden;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    char transcript_room[SYCASE_TRANSCRIPT_BYTES];
    char exchange_room[SYCASE_EXCHANGE_BYTES];
    char dump_room[SYCASE_DUMP_BYTES];
    char why_room[1024];
} sycase_old_work;

sycase_old_rc sycase_old_run(sycase_old_work *work, const sycase_def *def);
sycase_block sycase_old_block(const sycase_old_work *work);
const char *sycase_old_rc_text(sycase_old_rc result);

#endif
