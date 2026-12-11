#include "tools/parity/cases/money/tests/mocase_report.h"

#include <stdio.h>

#include "tools/parity/cases/money/mocase_bundle.h"

enum { SHOWN_BYTES = 200 };

static void show(const char *side, core_str_t line) {
    size_t shown = line.len < SHOWN_BYTES ? line.len : SHOWN_BYTES;
    fprintf(stderr, "  %s: %.*s\n", side, (int)shown, line.ptr);
}

size_t mocase_report_difference(const char *label, core_str_t golden, core_str_t fresh) {
    size_t number = mocase_line_difference(golden, fresh);
    if (number != 0) {
        fprintf(stderr, "%s differs at line %zu\n", label, number);
        show("golden", mocase_line_of(golden, number));
        show("fresh ", mocase_line_of(fresh, number));
    }
    return number;
}
