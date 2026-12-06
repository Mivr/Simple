#ifndef TOOLS_PARITY_CASES_PEOPLE_PEOPLE_OLD_H
#define TOOLS_PARITY_CASES_PEOPLE_PEOPLE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/people/people_bundle.h"
#include "tools/parity/cases/people/people_cases.h"

typedef enum people_old_rc {
    PEOPLE_OLD_OK = 0,
    PEOPLE_OLD_ARG,
    PEOPLE_OLD_TEXT,
    PEOPLE_OLD_FILES,
    PEOPLE_OLD_SEED,
    PEOPLE_OLD_STOPPED,
    PEOPLE_OLD_DUMP
} people_old_rc;

typedef struct people_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[PEOPLE_CASE_TEXT_BYTES];
    char transcript_room[PEOPLE_TRANSCRIPT_BYTES];
    char why_room[1024];
} people_old_work;

people_old_rc people_old_run(people_old_work *work, const people_case_def *def);
people_block people_old_block(const people_old_work *work);
const char *people_old_rc_text(people_old_rc result);

#endif
