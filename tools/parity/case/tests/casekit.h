#ifndef TOOLS_PARITY_CASE_TESTS_CASEKIT_H
#define TOOLS_PARITY_CASE_TESTS_CASEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/case/case.h"
#include "tools/parity/case/casecmp.h"

enum { CASEKIT_WHY_BYTES = 1024, CASEKIT_OUT_BYTES = 65536 };

typedef struct casekit_sides {
    const char *old_transcript;
    const char *new_transcript;
    const char *old_dump;
    const char *new_dump;
} casekit_sides;

case_rc casekit_read(const char *text);
case_rc casekit_read_bytes(const char *bytes, uint32_t len);
case_file *casekit_file(void);
const case_step *casekit_step(uint32_t index);
const char *casekit_why(void);
bool casekit_text_is(case_span span, const char *expected);
char *casekit_room(void);
core_buf_t *casekit_out(void);
const char *casekit_out_text(void);
case_rc casekit_accept(const char *accepted);
casecmp_verdict casekit_compare(const char *case_id, casekit_sides sides);
const char *casekit_report(void);
casecmp_counts casekit_counts(void);

#endif
