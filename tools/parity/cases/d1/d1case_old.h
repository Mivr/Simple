#ifndef TOOLS_PARITY_CASES_D1_D1CASE_OLD_H
#define TOOLS_PARITY_CASES_D1_D1CASE_OLD_H

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/d1/d1case.h"
#include "tools/parity/outside/parity_outside.h"

typedef enum {
    D1CASE_OLD_OK = 0,
    D1CASE_OLD_ARG,
    D1CASE_OLD_TEXT,
    D1CASE_OLD_FILES,
    D1CASE_OLD_STOPPED,
    D1CASE_OLD_DUMP
} d1case_old_rc;

typedef struct d1case_old_work {
    golden_old_work golden;
    case_file file;
    parity_outside_setup setup;
    core_buf_t transcript;
    core_buf_t exchanges;
    core_buf_t dump;
    char transcript_room[D1CASE_TRANSCRIPT_BYTES];
    char exchange_room[D1CASE_EXCHANGE_BYTES];
    char dump_room[D1CASE_DUMP_BYTES];
    char why_room[1024];
} d1case_old_work;

d1case_old_rc d1case_old_run(d1case_old_work *work, const d1case_def *def);
d1case_block d1case_old_block(const d1case_old_work *work);
const char *d1case_old_rc_text(d1case_old_rc result);

#endif
