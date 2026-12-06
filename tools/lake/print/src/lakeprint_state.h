#ifndef TOOLS_LAKE_PRINT_SRC_LAKEPRINT_STATE_H
#define TOOLS_LAKE_PRINT_SRC_LAKEPRINT_STATE_H

#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/src/lakeprint_text.h"

typedef struct lakeprint_state {
    const lakeprint_args *args;
    lakeprint_marks *marks;
    rawfile file;
    rawfile_guard guard;
    rawfile_opened opened;
    unsigned char *origin;
    unsigned char *window;
    uint64_t last_group;
    uint64_t start;
    uint64_t limit;
    lakeprint_line line;
} lakeprint_state;

lakeprint_rc lakeprint_start_after_mark(lakeprint_state *state);
lakeprint_rc lakeprint_print_rows(lakeprint_state *state);
lakeprint_rc lakeprint_mark_last_commit(lakeprint_state *state);

#endif
