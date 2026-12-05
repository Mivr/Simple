#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

enum { ASK_LABOUR_MONTH_TEXT = 8, ASK_LABOUR_FIRST_SHOWN = 0, ASK_LABOUR_LAST_SHOWN = 84005 };

core_buf_t *ask_labour_failure(const ask_labour_run *run) {
    if (args_failing(run->reader)) return NULL;
    args_fail(run->reader, "");
    return run->reader->text;
}

void ask_labour_put(core_buf_t *text, const char *piece) {
    core_buf_put_str(text, core_str_from_cstr(piece));
}

void ask_labour_put_person(const ask_labour_run *run, core_buf_t *text, uint32_t person) {
    core_str_t name = venue_people_name(run->people, person);
    if (name.len != 0u) {
        core_buf_put_str(text, name);
    } else {
        ask_labour_put(text, "person ");
        core_buf_put_u64(text, person);
    }
    ask_labour_put(text, " (");
    core_buf_put_u64(text, person);
    core_buf_put_char(text, ')');
}

static int32_t ask_labour_shown_day(int32_t day) {
    if (day < ASK_LABOUR_FIRST_SHOWN) return ASK_LABOUR_FIRST_SHOWN;
    return day > ASK_LABOUR_LAST_SHOWN ? ASK_LABOUR_LAST_SHOWN : day;
}

void ask_labour_put_day(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(ask_labour_shown_day(day), shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void ask_labour_put_month(core_buf_t *text, int32_t day) {
    char shown[ASK_LABOUR_MONTH_TEXT];
    size_t written = eutime_month_to_text(eutime_month_first(ask_labour_shown_day(day)), shown, sizeof shown);
    core_buf_put(text, shown, written);
}
