#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_OLD_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/bank/bkcase_bundle.h"
#include "tools/parity/cases/bank/bkcase_cases.h"

typedef enum {
    BKCASE_OLD_OK = 0,
    BKCASE_OLD_ARG,
    BKCASE_OLD_TEXT,
    BKCASE_OLD_FILES,
    BKCASE_OLD_SEED,
    BKCASE_OLD_STOPPED,
    BKCASE_OLD_DUMP
} bkcase_old_rc;

typedef struct bkcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[BKCASE_TEXT_BYTES];
    char transcript_room[BKCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} bkcase_old_work;

bkcase_old_rc bkcase_old_run(bkcase_old_work *work, const bkcase_def *def);
bkcase_old_rc bkcase_old_run_log(bkcase_old_work *work, core_str_t log, core_str_t text);
bkcase_old_rc bkcase_old_run_text(bkcase_old_work *work, bkcase_seed seed, core_str_t text);
bkcase_block bkcase_old_block(const bkcase_old_work *work);
const char *bkcase_old_rc_text(bkcase_old_rc result);

#endif
