#ifndef TOOLS_PARITY_CASES_INVOICES_IVCASE_OLD_H
#define TOOLS_PARITY_CASES_INVOICES_IVCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/invoices/ivcase_bundle.h"
#include "tools/parity/cases/invoices/ivcase_cases.h"

typedef enum {
    IVCASE_OLD_OK = 0,
    IVCASE_OLD_ARG,
    IVCASE_OLD_TEXT,
    IVCASE_OLD_FILES,
    IVCASE_OLD_SEED,
    IVCASE_OLD_STOPPED,
    IVCASE_OLD_DUMP
} ivcase_old_rc;

typedef struct ivcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[IVCASE_TEXT_BYTES];
    char transcript_room[IVCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} ivcase_old_work;

ivcase_old_rc ivcase_old_run(ivcase_old_work *work, const ivcase_def *def);
ivcase_old_rc ivcase_old_run_log(ivcase_old_work *work, core_str_t log, core_str_t text);
ivcase_old_rc ivcase_old_run_text(ivcase_old_work *work, ivcase_seed seed, core_str_t text);
ivcase_block ivcase_old_block(const ivcase_old_work *work);
const char *ivcase_old_rc_text(ivcase_old_rc result);

#endif
