#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_OLD_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/monthend/mecase_bundle.h"
#include "tools/parity/cases/monthend/mecase_cases.h"

typedef enum {
    MECASE_OLD_OK = 0,
    MECASE_OLD_ARG,
    MECASE_OLD_TEXT,
    MECASE_OLD_FILES,
    MECASE_OLD_SEED,
    MECASE_OLD_STOPPED,
    MECASE_OLD_DUMP
} mecase_old_rc;

typedef struct mecase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[MECASE_TEXT_BYTES];
    char transcript_room[MECASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} mecase_old_work;

mecase_old_rc mecase_old_run(mecase_old_work *work, const mecase_def *def);
mecase_old_rc mecase_old_run_log(mecase_old_work *work, core_str_t log, core_str_t text);
mecase_old_rc mecase_old_run_text(mecase_old_work *work, mecase_seed seed, core_str_t text);
mecase_block mecase_old_block(const mecase_old_work *work);
const char *mecase_old_rc_text(mecase_old_rc result);

#endif
