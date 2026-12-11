#ifndef TOOLS_PARITY_CASES_BOOKS_BOCASE_OLD_H
#define TOOLS_PARITY_CASES_BOOKS_BOCASE_OLD_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/books/bocase_bundle.h"
#include "tools/parity/cases/books/bocase_cases.h"

typedef enum {
    BOCASE_OLD_OK = 0,
    BOCASE_OLD_ARG,
    BOCASE_OLD_TEXT,
    BOCASE_OLD_FILES,
    BOCASE_OLD_SEED,
    BOCASE_OLD_STOPPED,
    BOCASE_OLD_DUMP
} bocase_old_rc;

typedef struct bocase_old_work {
    golden_old_work golden;
    case_file file;
    core_buf_t text;
    core_buf_t transcript;
    char text_room[BOCASE_TEXT_BYTES];
    char transcript_room[BOCASE_TRANSCRIPT_BYTES];
    char why_room[1024];
} bocase_old_work;

bocase_old_rc bocase_old_run(bocase_old_work *work, const bocase_def *def);
bocase_old_rc bocase_old_run_log(bocase_old_work *work, core_str_t log, core_str_t text);
bocase_old_rc bocase_old_run_text(bocase_old_work *work, bocase_seed seed, core_str_t text);
bocase_block bocase_old_block(const bocase_old_work *work);
const char *bocase_old_rc_text(bocase_old_rc result);

#endif
