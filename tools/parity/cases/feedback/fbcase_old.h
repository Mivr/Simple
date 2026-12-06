#ifndef TOOLS_PARITY_CASES_FEEDBACK_FBCASE_OLD_H
#define TOOLS_PARITY_CASES_FEEDBACK_FBCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/feedback/fbcase_bundle.h"
#include "tools/parity/cases/feedback/fbcase_cases.h"

typedef enum fbcase_old_rc {
    FBCASE_OLD_OK = 0,
    FBCASE_OLD_ARG,
    FBCASE_OLD_TEXT,
    FBCASE_OLD_FILES,
    FBCASE_OLD_SEED,
    FBCASE_OLD_STOPPED,
    FBCASE_OLD_DUMP
} fbcase_old_rc;

typedef struct fbcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[FBCASE_TEXT_BYTES];
    char transcript_room[FBCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} fbcase_old_work;

fbcase_old_rc fbcase_old_run(fbcase_old_work *work, const fbcase_def *def);
fbcase_old_rc fbcase_old_run_log(fbcase_old_work *work, core_str_t log, core_str_t text);
fbcase_old_rc fbcase_old_run_text(fbcase_old_work *work, fbcase_seed seed, core_str_t text);
fbcase_block fbcase_old_block(const fbcase_old_work *work);
const char *fbcase_old_rc_text(fbcase_old_rc result);

#endif
