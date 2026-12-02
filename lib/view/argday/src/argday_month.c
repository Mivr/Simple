#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/src/argday_internal.h"

static bool month_of(core_str_t text, int32_t *month_first) {
    int32_t first = 0;
    if (!eutime_month_from_text(text, &first)) return false;
    if (first < ARGDAY_DAY_2000_FIRST || first > ARGDAY_DAY_2000_LAST) return false;
    *month_first = first;
    return true;
}

args_rc argday_month(args_reader *reader, const args_field *field, int32_t *value) {
    core_str_t text = {NULL, 0};
    int32_t first = 0;
    args_rc given = argday_text(reader, field, value, &text);
    if (given != ARGS_GIVEN) return given;
    if (!month_of(text, &first)) return argday_refuse(reader, argday_bad(field));
    *value = first;
    return ARGS_GIVEN;
}

args_rc argday_month_started(args_reader *reader, const args_field *field, int32_t *value) {
    core_str_t text = {NULL, 0};
    int32_t first = 0;
    args_rc given = argday_text(reader, field, value, &text);
    if (given != ARGS_GIVEN) return given;
    if (!month_of(text, &first)) return argday_refuse(reader, field->wrong);
    if (first > eutime_month_first(reader->today)) return argday_refuse(reader, argday_bad(field));
    *value = first;
    return ARGS_GIVEN;
}
