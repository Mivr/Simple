#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_OLD_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/labour/lbcase_bundle.h"
#include "tools/parity/cases/labour/lbcase_cases.h"

typedef enum lbcase_old_rc {
    LBCASE_OLD_OK = 0,
    LBCASE_OLD_ARG,
    LBCASE_OLD_TEXT,
    LBCASE_OLD_FILES,
    LBCASE_OLD_SEED,
    LBCASE_OLD_STOPPED,
    LBCASE_OLD_DUMP
} lbcase_old_rc;

typedef struct lbcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[LBCASE_TEXT_BYTES];
    char transcript_room[LBCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} lbcase_old_work;

lbcase_old_rc lbcase_old_run(lbcase_old_work *work, const lbcase_def *def);
lbcase_old_rc lbcase_old_run_log(lbcase_old_work *work, core_str_t log, core_str_t text);
lbcase_old_rc lbcase_old_run_text(lbcase_old_work *work, lbcase_seed seed, core_str_t text);
lbcase_block lbcase_old_block(const lbcase_old_work *work);
const char *lbcase_old_rc_text(lbcase_old_rc result);

#endif
