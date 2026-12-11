#ifndef TOOLS_PARITY_CASES_VIVA_VVCASE_OLD_H
#define TOOLS_PARITY_CASES_VIVA_VVCASE_OLD_H

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/viva/vvcase.h"
#include "tools/parity/outside/parity_outside.h"

typedef enum {
    VVCASE_OLD_OK = 0,
    VVCASE_OLD_ARG,
    VVCASE_OLD_TEXT,
    VVCASE_OLD_FILES,
    VVCASE_OLD_STOPPED,
    VVCASE_OLD_DUMP
} vvcase_old_rc;

typedef struct vvcase_old_work {
    golden_old_work golden;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    char transcript_room[VVCASE_TRANSCRIPT_BYTES];
    char exchange_room[VVCASE_EXCHANGE_BYTES];
    char dump_room[VVCASE_DUMP_BYTES];
    char why_room[1024];
} vvcase_old_work;

vvcase_old_rc vvcase_old_run(vvcase_old_work *work, const vvcase_def *def);
vvcase_block vvcase_old_block(const vvcase_old_work *work);
const char *vvcase_old_rc_text(vvcase_old_rc result);

#endif
