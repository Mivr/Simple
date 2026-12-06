#ifndef TOOLS_PARITY_CASES_CALCASE_CALCASE_OLD_H
#define TOOLS_PARITY_CASES_CALCASE_CALCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/calendar/calcase_bundle.h"
#include "tools/parity/cases/calendar/calcase_cases.h"

typedef enum calcase_old_rc {
    CALCASE_OLD_OK = 0,
    CALCASE_OLD_ARG,
    CALCASE_OLD_TEXT,
    CALCASE_OLD_FILES,
    CALCASE_OLD_SEED,
    CALCASE_OLD_STOPPED,
    CALCASE_OLD_DUMP
} calcase_old_rc;

typedef struct calcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[CALCASE_CASE_TEXT_BYTES];
    char transcript_room[CALCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} calcase_old_work;

calcase_old_rc calcase_old_run(calcase_old_work *work, const calcase_case_def *def);
calcase_block calcase_old_block(const calcase_old_work *work);
const char *calcase_old_rc_text(calcase_old_rc result);

#endif
