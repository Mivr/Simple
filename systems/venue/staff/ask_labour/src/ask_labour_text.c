#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

core_buf_t *ask_labour_failure(const ask_labour_run *run) {
    if (args_failing(run->reader)) return NULL;
    args_fail(run->reader, "");
    return run->reader->text;
}

void ask_labour_put(core_buf_t *text, const char *piece) {
    core_buf_put_str(text, core_str_from_cstr(piece));
}

void ask_labour_put_month(core_buf_t *text, int32_t day) {
    char shown[WORDS_MONTH_BYTES];
    core_buf_put(text, shown, words_month_text(day, shown, sizeof shown));
}
