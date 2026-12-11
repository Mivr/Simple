#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_OLD_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/cash/cscase_bundle.h"
#include "tools/parity/cases/cash/cscase_cases.h"

typedef enum {
    CSCASE_OLD_OK = 0,
    CSCASE_OLD_ARG,
    CSCASE_OLD_TEXT,
    CSCASE_OLD_FILES,
    CSCASE_OLD_SEED,
    CSCASE_OLD_STOPPED,
    CSCASE_OLD_DUMP
} cscase_old_rc;

typedef struct cscase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[CSCASE_TEXT_BYTES];
    char transcript_room[CSCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} cscase_old_work;

cscase_old_rc cscase_old_run(cscase_old_work *work, const cscase_def *def);
cscase_old_rc cscase_old_run_log(cscase_old_work *work, core_str_t log, core_str_t text);
cscase_old_rc cscase_old_run_text(cscase_old_work *work, cscase_seed seed, core_str_t text);
cscase_block cscase_old_block(const cscase_old_work *work);
const char *cscase_old_rc_text(cscase_old_rc result);

#endif
