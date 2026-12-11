#ifndef TOOLS_PARITY_CASES_ICASH_ICCASE_OLD_H
#define TOOLS_PARITY_CASES_ICASH_ICCASE_OLD_H

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/icash/iccase.h"
#include "tools/parity/outside/parity_outside.h"

typedef enum {
    ICCASE_OLD_OK = 0,
    ICCASE_OLD_ARG,
    ICCASE_OLD_TEXT,
    ICCASE_OLD_FILES,
    ICCASE_OLD_STOPPED,
    ICCASE_OLD_DUMP
} iccase_old_rc;

typedef struct iccase_old_work {
    golden_old_work golden;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    char transcript_room[ICCASE_TRANSCRIPT_BYTES];
    char exchange_room[ICCASE_EXCHANGE_BYTES];
    char dump_room[ICCASE_DUMP_BYTES];
    char why_room[1024];
} iccase_old_work;

iccase_old_rc iccase_old_run(iccase_old_work *work, const iccase_def *def);
iccase_block iccase_old_block(const iccase_old_work *work);
const char *iccase_old_rc_text(iccase_old_rc result);

#endif
