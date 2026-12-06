#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_OLD_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/shifts/shcase_bundle.h"
#include "tools/parity/cases/shifts/shcase_cases.h"

typedef enum shcase_old_rc {
    SHCASE_OLD_OK = 0,
    SHCASE_OLD_ARG,
    SHCASE_OLD_TEXT,
    SHCASE_OLD_FILES,
    SHCASE_OLD_SEED,
    SHCASE_OLD_STOPPED,
    SHCASE_OLD_DUMP
} shcase_old_rc;

typedef struct shcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[SHCASE_TEXT_BYTES];
    char transcript_room[SHCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} shcase_old_work;

shcase_old_rc shcase_old_run(shcase_old_work *work, const shcase_def *def);
shcase_old_rc shcase_old_run_log(shcase_old_work *work, core_str_t log, core_str_t text);
shcase_old_rc shcase_old_run_text(shcase_old_work *work, shcase_seed seed, core_str_t text);
shcase_block shcase_old_block(const shcase_old_work *work);
const char *shcase_old_rc_text(shcase_old_rc result);

#endif
