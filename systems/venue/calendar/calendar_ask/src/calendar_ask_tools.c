#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

static const char *const calendar_ask_upcoming_names[] = {"limit", "brand"};

static const args_keys calendar_ask_upcoming_keys = {.names = calendar_ask_upcoming_names, .count = 2,
                                                     .echo = ARGS_ECHO_NONE,
                                                     .before = "unknown argument; the arguments are limit and brand",
                                                     .after = ""};

static const args_keys calendar_ask_series_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE,
                                                   .before = "list_series takes no arguments", .after = ""};

static const args_field calendar_ask_limit_field = {.name = "limit", .missing = NULL,
                                                    .wrong = "limit must be an integer from 1 to 50", .bad = NULL,
                                                    .low = CALENDAR_ASK_LIMIT_LEAST, .high = CALENDAR_LIMIT_MAX};

static const args_field calendar_ask_brand_field = {.name = "brand", .missing = NULL,
                                                    .wrong = "brand must be a string", .bad = NULL, .low = 0,
                                                    .high = 0};

void calendar_ask_brand(const calendar_ask_run *run, uint8_t *brand) {
    core_str_t name = {NULL, 0};
    if (args_string(run->reader, &calendar_ask_brand_field, &name) != ARGS_GIVEN) return;
    *brand = calendar_ask_brand_named(run->calendar, name);
    if (*brand == 0u) args_fail(run->reader, "unknown brand");
}

void calendar_ask_upcoming(const calendar_ask_run *run) {
    int64_t limit = CALENDAR_ASK_LIMIT_DEFAULT;
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_UPCOMING};
    (void)args_known(run->reader, &calendar_ask_upcoming_keys);
    (void)args_i64(run->reader, &calendar_ask_limit_field, &limit);
    calendar_ask_brand(run, &answered.brand);
    if (args_failing(run->reader)) {
        calendar_ask_refuse(run);
        return;
    }
    answered.limit = (uint8_t)limit;
    calendar_ask_read(run, &answered);
}

void calendar_ask_series(const calendar_ask_run *run) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_SERIES};
    (void)args_known(run->reader, &calendar_ask_series_keys);
    if (args_failing(run->reader)) {
        calendar_ask_refuse(run);
        return;
    }
    calendar_ask_read(run, &answered);
}
