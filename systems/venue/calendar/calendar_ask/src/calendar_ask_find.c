#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

typedef struct calendar_ask_nights_given {
    const json_value_t *date;
    const json_value_t *from;
    const json_value_t *until;
} calendar_ask_nights_given;

static const char *const calendar_ask_find_names[] = {"date", "from_date", "to_date", "brand", "series_id", "offset"};

static const args_keys calendar_ask_find_keys = {
    .names = calendar_ask_find_names, .count = 6, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset", .after = ""};

static const args_field calendar_ask_date_field = {.name = "date", .missing = NULL,
                                                   .wrong = "date must be a date as YYYY-MM-DD", .bad = NULL, .low = 0,
                                                   .high = 0};

static const args_field calendar_ask_from_field = {.name = "from_date", .missing = NULL,
                                                   .wrong = "from_date must be a date as YYYY-MM-DD", .bad = NULL,
                                                   .low = 0, .high = 0};

static const args_field calendar_ask_to_field = {.name = "to_date", .missing = NULL,
                                                 .wrong = "to_date must be a date as YYYY-MM-DD", .bad = NULL, .low = 0,
                                                 .high = 0};

static const args_field calendar_ask_series_field = {.name = "series_id", .missing = NULL,
                                                     .wrong = "series_id must be a string", .bad = NULL, .low = 0,
                                                     .high = 0};

static const args_field calendar_ask_series_probe = {.name = "series_id", .missing = NULL, .wrong = "", .bad = NULL,
                                                     .low = 0, .high = 0};

static const args_field calendar_ask_offset_field = {.name = "offset", .missing = NULL,
                                                     .wrong = "offset must be an integer, 0 or more", .bad = NULL,
                                                     .low = 0, .high = INT64_MAX};

static void calendar_ask_presence(args_reader *reader, calendar_ask_nights_given *given) {
    given->date = args_value(reader, "date");
    given->from = args_value(reader, "from_date");
    given->until = args_value(reader, "to_date");
    if (given->date != NULL && (given->from != NULL || given->until != NULL)) {
        args_fail(reader, "give either date or from_date and to_date, not both");
    } else if (given->date == NULL && given->from == NULL && given->until == NULL) {
        args_fail(reader, "give date, or from_date and to_date");
    } else if (given->date == NULL && (given->from == NULL || given->until == NULL)) {
        args_fail(reader, "from_date and to_date go together");
    }
}

static void calendar_ask_nights(args_reader *reader, calendar_answered *answered) {
    calendar_ask_nights_given given = {NULL, NULL, NULL};
    calendar_ask_presence(reader, &given);
    if (given.date != NULL) {
        (void)argday_day_1970(reader, &calendar_ask_date_field, &answered->first_night);
        answered->last_night = answered->first_night;
        return;
    }
    answered->outcome = CALENDAR_OUTCOME_FOUND_RANGE;
    (void)argday_day_1970(reader, &calendar_ask_from_field, &answered->first_night);
    (void)argday_day_1970(reader, &calendar_ask_to_field, &answered->last_night);
    if (args_failing(reader)) return;
    if (answered->last_night < answered->first_night) {
        args_fail(reader, "to_date must not be before from_date");
    } else if (answered->last_night - answered->first_night + 1 > CALENDAR_ASK_NIGHTS_MAX) {
        args_fail(reader, "the range is at most 62 nights");
    }
}

static bool calendar_ask_series_is_uuid(const args_reader *reader, uint8_t series[16]) {
    char spare[8];
    core_buf_t ignored;
    args_reader probe = *reader;
    (void)core_buf_init(&ignored, spare, sizeof spare);
    probe.text = &ignored;
    return argtext_uuid(&probe, &calendar_ask_series_probe, series) == ARGS_GIVEN;
}

static void calendar_ask_series_of(const calendar_ask_run *run, calendar_answered *answered) {
    core_str_t text = {NULL, 0};
    size_t found = 0;
    if (args_string(run->reader, &calendar_ask_series_field, &text) != ARGS_GIVEN) return;
    answered->series_given = 1;
    if (calendar_ask_series_is_uuid(run->reader, answered->series_id)) return;
    found = calendar_ask_series_named(run->calendar, text, answered->series_id);
    if (found == 0u) {
        args_fail(run->reader, "unknown series");
    } else if (found > 1u) {
        args_fail(run->reader, "more than one series has that name; give its id");
    }
}

void calendar_ask_find(const calendar_ask_run *run) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_FOUND};
    (void)args_known(run->reader, &calendar_ask_find_keys);
    calendar_ask_nights(run->reader, &answered);
    calendar_ask_brand(run, &answered.brand);
    calendar_ask_series_of(run, &answered);
    (void)args_i64(run->reader, &calendar_ask_offset_field, &answered.offset);
    if (args_failing(run->reader)) {
        calendar_ask_refuse(run);
        return;
    }
    calendar_ask_read(run, &answered);
}
