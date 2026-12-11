#include "tools/parity/cases/invoices/tests/ivcase_report.h"

#include <stdio.h>

#include "tools/parity/cases/invoices/ivcase_bundle.h"

enum { SHOWN_BYTES = 200 };

static void show(const char *side, core_str_t line) {
    size_t shown = line.len < SHOWN_BYTES ? line.len : SHOWN_BYTES;
    fprintf(stderr, "  %s: %.*s\n", side, (int)shown, line.ptr);
}

size_t ivcase_report_difference(const char *label, core_str_t golden, core_str_t fresh) {
    size_t number = ivcase_line_difference(golden, fresh);
    if (number != 0) {
        fprintf(stderr, "%s differs at line %zu\n", label, number);
        show("golden", ivcase_line_of(golden, number));
        show("fresh ", ivcase_line_of(fresh, number));
    }
    return number;
}
