#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char ask_shifts_forbidden[] =
    "use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person";

static const char *const ask_shifts_list_names[] = {"event_id", "date", "from_date", "to_date", "person", "offset"};

static const args_keys ask_shifts_list_keys = {
    .names = ask_shifts_list_names, .count = 6, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
    .after = "; the arguments are event_id, date, from_date, to_date, person, offset"};

static const char *const ask_shifts_offset_names[] = {"offset"};

static const args_keys ask_shifts_my_keys = {.names = ask_shifts_offset_names, .count = 1,
                                             .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                             .after = "; the arguments are offset"};

static const args_keys ask_shifts_no_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_QUESTION,
                                             .before = "unknown argument ",
                                             .after = "; the tool takes no arguments"};

static const args_field ask_shifts_date_field = {.name = "date", .missing = NULL,
                                                 .wrong = "date must be a date YYYY-MM-DD", .bad = NULL, .low = 0,
                                                 .high = 0};

static const args_field ask_shifts_from_field = {.name = "from_date", .missing = NULL,
                                                 .wrong = "from_date must be a date YYYY-MM-DD", .bad = NULL,
                                                 .low = 0, .high = 0};

static const args_field ask_shifts_to_field = {.name = "to_date", .missing = NULL,
                                               .wrong = "to_date must be a date YYYY-MM-DD", .bad = NULL, .low = 0,
                                               .high = 0};

_Static_assert(ASK_SHIFTS_RANGE_NIGHTS == 31, "the list_shifts texts say 31 nights");

static void ask_shifts_list_forms(const ask_shifts_run *run, staff_answered_shifts *answered, int32_t *date) {
    (void)argday_day_1970(run->reader, &ask_shifts_date_field, date);
    (void)argday_day_1970(run->reader, &ask_shifts_from_field, &answered->from_night);
    (void)argday_day_1970(run->reader, &ask_shifts_to_field, &answered->to_night);
    ask_shifts_person(run, false, &answered->person);
    ask_shifts_offset(run, &answered->offset);
}

static void ask_shifts_list_span(const ask_shifts_run *run, staff_answered_shifts *answered, int32_t date) {
    bool by_date = ask_shifts_given(run, "date");
    if (by_date) {
        answered->from_night = date;
        answered->to_night = date;
    }
    if (answered->to_night < answered->from_night) {
        args_fail(run->reader, "to_date must not be before from_date");
    } else if (answered->to_night - answered->from_night >= ASK_SHIFTS_RANGE_NIGHTS) {
        args_fail(run->reader, "a range holds at most 31 nights");
    }
    answered->target = by_date ? STAFF_TARGET_NIGHT : STAFF_TARGET_RANGE;
}

static bool ask_shifts_list_forbidden(const ask_shifts_run *run, const staff_answered_shifts *answered) {
    bool by_range = ask_shifts_given(run, "from_date");
    bool by_date = ask_shifts_given(run, "date");
    if (by_date && by_range) return true;
    return ask_shifts_given(run, "event_id") && (by_date || by_range || answered->person != 0u);
}

static void ask_shifts_list_target(const ask_shifts_run *run, staff_answered_shifts *answered, int32_t date) {
    bool by_range = ask_shifts_given(run, "from_date");
    bool by_event = ask_shifts_given(run, "event_id");
    bool by_date = ask_shifts_given(run, "date");
    shifts_event event;
    if (by_range != ask_shifts_given(run, "to_date")) {
        args_fail(run->reader, "from_date and to_date must be given together");
    } else if (ask_shifts_list_forbidden(run, answered)) {
        args_fail(run->reader, ask_shifts_forbidden);
    } else if (by_date || by_range) {
        ask_shifts_list_span(run, answered, date);
    } else if (by_event) {
        memset(&event, 0, sizeof event);
        ask_shifts_event_id(run, &event);
        memcpy(answered->event, event.identity, STAFF_ID_BYTES);
        answered->target = STAFF_TARGET_EVENT;
    }
}

void ask_shifts_list_shifts(const ask_shifts_run *run) {
    staff_answered_shifts answered;
    int32_t date = 0;
    memset(&answered, 0, sizeof answered);
    if (!ask_shifts_begin(run, &ask_shifts_list_keys)) return;
    ask_shifts_list_forms(run, &answered, &date);
    if (!args_failing(run->reader)) ask_shifts_list_target(run, &answered, date);
    if (ask_shifts_refused(run)) return;
    ask_shifts_read(run, &answered);
}

void ask_shifts_my_shifts(const ask_shifts_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    if (!ask_shifts_begin(run, &ask_shifts_my_keys)) return;
    ask_shifts_offset(run, &answered.offset);
    answered.person = run->call->ticket.person;
    if (answered.person == 0u) args_fail(run->reader, "you are not signed in as a person");
    if (ask_shifts_refused(run)) return;
    ask_shifts_read(run, &answered);
}

void ask_shifts_list_positions(const ask_shifts_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    if (!ask_shifts_begin(run, &ask_shifts_no_keys)) return;
    ask_shifts_read(run, &answered);
}
