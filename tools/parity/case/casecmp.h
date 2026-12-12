#ifndef TOOLS_PARITY_CASE_CASECMP_H
#define TOOLS_PARITY_CASE_CASECMP_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/parity/case/case.h"

enum { CASECMP_ENTRIES = 4096, CASECMP_ACCEPTED_BYTES = 4194304 };

typedef enum { CASECMP_PASS = 0, CASECMP_FAIL = 1, CASECMP_E_ARG = 2 } casecmp_verdict;

typedef enum { CASECMP_AT_STEP = 1, CASECMP_AT_DUMP = 2 } casecmp_place;

typedef enum { CASECMP_PLAIN = 0, CASECMP_POLL_EDGE = 1, CASECMP_RESTART_CUT = 2, CASECMP_LEAD = 3, CASECMP_UNANSWERED_REPEAT = 4 } casecmp_class;

enum { CASECMP_LEAD_MOST = 5 };

typedef struct casecmp_entry {
    uint32_t place;
    uint32_t step;
    uint32_t line;
    uint32_t used;
    uint32_t kind;
    uint32_t reserved;
    core_str_t case_id;
    core_str_t selector;
    core_str_t old_line;
    core_str_t new_line;
    core_str_t reference;
    core_str_t cause;
} casecmp_entry;

typedef struct casecmp_accepted {
    uint32_t count;
    uint32_t reserved;
    casecmp_entry entry[CASECMP_ENTRIES];
} casecmp_accepted;

typedef struct casecmp_pair {
    core_str_t old_text;
    core_str_t new_text;
} casecmp_pair;

typedef struct casecmp_input {
    core_str_t case_id;
    casecmp_pair transcript;
    casecmp_pair dump;
} casecmp_input;

typedef struct casecmp_counts {
    uint32_t equal;
    uint32_t accepted;
    uint32_t differing;
} casecmp_counts;

case_rc casecmp_read(casecmp_accepted *accepted, core_str_t bytes, core_buf_t *why);
casecmp_verdict casecmp_run(const casecmp_input *input, casecmp_accepted *accepted, casecmp_counts *counts,
                            core_buf_t *report);

#endif
