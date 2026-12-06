#ifndef TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_OLD_H
#define TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/reservations/rvcase_bundle.h"
#include "tools/parity/cases/reservations/rvcase_cases.h"

typedef enum rvcase_old_rc {
    RVCASE_OLD_OK = 0,
    RVCASE_OLD_ARG,
    RVCASE_OLD_TEXT,
    RVCASE_OLD_FILES,
    RVCASE_OLD_SEED,
    RVCASE_OLD_STOPPED,
    RVCASE_OLD_DUMP
} rvcase_old_rc;

typedef struct rvcase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[RVCASE_TEXT_BYTES];
    char transcript_room[RVCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} rvcase_old_work;

rvcase_old_rc rvcase_old_run(rvcase_old_work *work, const rvcase_def *def);
rvcase_old_rc rvcase_old_run_text(rvcase_old_work *work, rvcase_seed seed, core_str_t text);
rvcase_block rvcase_old_block(const rvcase_old_work *work);
const char *rvcase_old_rc_text(rvcase_old_rc result);

#endif
