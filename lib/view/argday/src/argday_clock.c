#include "lib/view/argday/src/argday_internal.h"

enum {
    CLOCK_TEXT_BYTES = 5,
    CLOCK_COLON_AT = 2,
    CLOCK_MINUTES_AT = 3,
    DECIMAL_BASE = 10,
    HOURS_PER_DAY = 24,
    ARRIVAL_HOURS = 100,
    MINUTES_PER_HOUR = 60
};

typedef struct argday_clock {
    uint16_t hours;
    uint16_t minutes;
} argday_clock;

static bool digit_pair(const char *pair, uint16_t *number) {
    if (pair[0] < '0' || pair[0] > '9' || pair[1] < '0' || pair[1] > '9') return false;
    *number = (uint16_t)((pair[0] - '0') * DECIMAL_BASE + (pair[1] - '0'));
    return true;
}

static bool clock_of(core_str_t text, argday_clock *clock) {
    if (text.ptr == NULL || text.len != CLOCK_TEXT_BYTES || text.ptr[CLOCK_COLON_AT] != ':') return false;
    if (!digit_pair(text.ptr, &clock->hours)) return false;
    return digit_pair(text.ptr + CLOCK_MINUTES_AT, &clock->minutes) && clock->minutes < MINUTES_PER_HOUR;
}

static args_rc read_clock(args_reader *reader, const args_field *field, uint16_t *value, uint16_t hours_below) {
    core_str_t text = {NULL, 0};
    argday_clock clock = {0, 0};
    args_rc given = argday_text(reader, field, value, &text);
    if (given != ARGS_GIVEN) return given;
    if (!clock_of(text, &clock) || clock.hours >= hours_below) return argday_refuse(reader, argday_bad(field));
    *value = (uint16_t)(clock.hours * MINUTES_PER_HOUR + clock.minutes);
    return ARGS_GIVEN;
}

args_rc argday_clock_hm(args_reader *reader, const args_field *field, uint16_t *value) {
    return read_clock(reader, field, value, HOURS_PER_DAY);
}

args_rc argday_arrival(args_reader *reader, const args_field *field, uint16_t *value) {
    return read_clock(reader, field, value, ARRIVAL_HOURS);
}
