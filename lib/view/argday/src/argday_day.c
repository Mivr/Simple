#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/src/argday_internal.h"

typedef struct argday_span {
    int32_t first;
    int32_t last;
} argday_span;

static const argday_span span_1970 = {ARGDAY_DAY_1970_FIRST, ARGDAY_DAY_1970_LAST};
static const argday_span span_2000 = {ARGDAY_DAY_2000_FIRST, ARGDAY_DAY_2000_LAST};

static args_rc read_day(args_reader *reader, const args_field *field, int32_t *value, const argday_span *span) {
    core_str_t text = {NULL, 0};
    int32_t day = 0;
    args_rc given = argday_text(reader, field, value, &text);
    if (given != ARGS_GIVEN) return given;
    if (!eutime_day_from_text(text, &day) || day < span->first || day > span->last) {
        return argday_refuse(reader, argday_bad(field));
    }
    *value = day;
    return ARGS_GIVEN;
}

args_rc argday_day_1970(args_reader *reader, const args_field *field, int32_t *value) {
    return read_day(reader, field, value, &span_1970);
}

args_rc argday_day_2000(args_reader *reader, const args_field *field, int32_t *value) {
    return read_day(reader, field, value, &span_2000);
}
