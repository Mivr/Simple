#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_OLD_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/notifications/ntcase_bundle.h"
#include "tools/parity/cases/notifications/ntcase_cases.h"

typedef enum {
    NTCASE_OLD_OK = 0,
    NTCASE_OLD_ARG,
    NTCASE_OLD_TEXT,
    NTCASE_OLD_FILES,
    NTCASE_OLD_SEED,
    NTCASE_OLD_STOPPED,
    NTCASE_OLD_DUMP
} ntcase_old_rc;

typedef struct ntcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[NTCASE_TEXT_BYTES];
    char transcript_room[NTCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} ntcase_old_work;

ntcase_old_rc ntcase_old_run(ntcase_old_work *work, const ntcase_def *def);
ntcase_old_rc ntcase_old_run_log(ntcase_old_work *work, core_str_t log, core_str_t text);
ntcase_old_rc ntcase_old_run_text(ntcase_old_work *work, ntcase_seed seed, core_str_t text);
ntcase_block ntcase_old_block(const ntcase_old_work *work);
const char *ntcase_old_rc_text(ntcase_old_rc result);

#endif
