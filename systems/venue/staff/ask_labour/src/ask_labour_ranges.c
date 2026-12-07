#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static const char *const ask_labour_report_names[] = {"month", "to_month", "person", "offset"};
static const char *const ask_labour_coverage_names[] = {"date", "from_date", "to_date", "offset"};

static const args_keys ask_labour_report_keys = {.names = ask_labour_report_names, .count = 4,
                                                 .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                 .after = "."};

static const args_keys ask_labour_coverage_keys = {.names = ask_labour_coverage_names, .count = 4,
                                                   .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                   .after = "."};

typedef struct ask_labour_nights {
    int32_t date;
    int32_t from_day;
    int32_t to_day;
    bool has_date;
    bool has_from;
    bool has_to;
} ask_labour_nights;

_Static_assert(ASK_LABOUR_MONTHS_MAX == 4 && ASK_LABOUR_NIGHTS_MAX == 31, "the range texts say four months, 31 nights");

static void ask_labour_months_ok(const ask_labour_run *run, int32_t first_month, int32_t last_month) {
    int32_t month = first_month;
    int counted = 1;
    if (first_month == 0) {
        args_fail(run->reader, "month: required.");
        return;
    }
    if (last_month < first_month) {
        args_fail(run->reader, "to_month: must not be before month.");
        return;
    }
    while (month < last_month && counted <= ASK_LABOUR_MONTHS_MAX) {
        month = eutime_month_next(month);
        counted++;
    }
    if (counted > ASK_LABOUR_MONTHS_MAX) args_fail(run->reader, "to_month: give at most four months from month.");
}

void ask_labour_labour_report(const ask_labour_run *run) {
    staff_answered_report answered = {.outcome = STAFF_OUTCOME_READ};
    int32_t first_month = eutime_month_first(eutime_local_day(run->now_s, VENUE_CALENDAR_UTC_OFFSET_S));
    int32_t last_month = 0;
    if (!ask_labour_begin(run, &ask_labour_report_keys)) return;
    (void)ask_labour_month(run, "month", false, &first_month);
    last_month = first_month;
    (void)ask_labour_month(run, "to_month", false, &last_month);
    ask_labour_person(run, &answered.person);
    ask_labour_offset(run, &answered.offset);
    if (!args_failing(run->reader)) ask_labour_months_ok(run, first_month, last_month);
    if (ask_labour_refused(run)) return;
    answered.from_day = first_month;
    answered.to_day = eutime_month_next(last_month) - 1;
    ask_labour_report(run, &answered);
}

static void ask_labour_nights_read(const ask_labour_run *run, ask_labour_nights *nights) {
    nights->has_date = ask_labour_day(run, "date", &nights->date) == ARGS_GIVEN;
    nights->has_from = ask_labour_day(run, "from_date", &nights->from_day) == ARGS_GIVEN;
    nights->has_to = ask_labour_day(run, "to_date", &nights->to_day) == ARGS_GIVEN;
}

static void ask_labour_forms_ok(const ask_labour_run *run, const ask_labour_nights *nights) {
    if (nights->has_date && (nights->has_from || nights->has_to)) {
        args_fail(run->reader, "date: give either date or from_date and to_date.");
    } else if (nights->has_from && !nights->has_to) {
        args_fail(run->reader, "to_date: required with from_date.");
    } else if (nights->has_to && !nights->has_from) {
        args_fail(run->reader, "from_date: required with to_date.");
    }
}

static void ask_labour_span_ok(const ask_labour_run *run, const ask_labour_nights *nights) {
    if (args_failing(run->reader) || !nights->has_from) return;
    if (nights->to_day < nights->from_day) {
        args_fail(run->reader, "to_date: must not be before from_date.");
    } else if (nights->to_day - nights->from_day >= ASK_LABOUR_NIGHTS_MAX) {
        args_fail(run->reader, "to_date: give at most 31 nights from from_date.");
    }
}

void ask_labour_coverage(const ask_labour_run *run) {
    staff_answered_report answered = {.outcome = STAFF_OUTCOME_READ};
    ask_labour_nights nights = {.date = 0};
    if (!ask_labour_begin(run, &ask_labour_coverage_keys)) return;
    ask_labour_nights_read(run, &nights);
    ask_labour_offset(run, &answered.offset);
    if (!args_failing(run->reader)) ask_labour_forms_ok(run, &nights);
    ask_labour_span_ok(run, &nights);
    if (ask_labour_refused(run)) return;
    if (nights.has_date) {
        answered.from_day = nights.date;
    } else if (nights.has_from) {
        answered.from_day = nights.from_day;
        answered.to_day = nights.to_day;
    }
    ask_labour_report(run, &answered);
}
