#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_OLD_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/money/mocase_bundle.h"
#include "tools/parity/cases/money/mocase_cases.h"

typedef enum {
    MOCASE_OLD_OK = 0,
    MOCASE_OLD_ARG,
    MOCASE_OLD_TEXT,
    MOCASE_OLD_FILES,
    MOCASE_OLD_SEED,
    MOCASE_OLD_STOPPED,
    MOCASE_OLD_DUMP
} mocase_old_rc;

typedef struct mocase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[MOCASE_TEXT_BYTES];
    char transcript_room[MOCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} mocase_old_work;

mocase_old_rc mocase_old_run(mocase_old_work *work, const mocase_def *def);
mocase_old_rc mocase_old_run_log(mocase_old_work *work, core_str_t log, core_str_t text);
mocase_old_rc mocase_old_run_text(mocase_old_work *work, mocase_seed seed, core_str_t text);
mocase_block mocase_old_block(const mocase_old_work *work);
const char *mocase_old_rc_text(mocase_old_rc result);

#endif
