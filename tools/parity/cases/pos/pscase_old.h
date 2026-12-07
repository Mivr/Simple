#ifndef TOOLS_PARITY_CASES_POS_PSCASE_OLD_H
#define TOOLS_PARITY_CASES_POS_PSCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/pos/pscase_bundle.h"
#include "tools/parity/cases/pos/pscase_cases.h"

typedef enum {
    PSCASE_OLD_OK = 0,
    PSCASE_OLD_ARG,
    PSCASE_OLD_TEXT,
    PSCASE_OLD_FILES,
    PSCASE_OLD_SEED,
    PSCASE_OLD_STOPPED,
    PSCASE_OLD_DUMP
} pscase_old_rc;

typedef struct pscase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[PSCASE_TEXT_BYTES];
    char transcript_room[PSCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} pscase_old_work;

pscase_old_rc pscase_old_run(pscase_old_work *work, const pscase_def *def);
pscase_old_rc pscase_old_run_log(pscase_old_work *work, core_str_t log, core_str_t text);
pscase_old_rc pscase_old_run_text(pscase_old_work *work, pscase_seed seed, core_str_t text);
pscase_block pscase_old_block(const pscase_old_work *work);
const char *pscase_old_rc_text(pscase_old_rc result);

#endif
