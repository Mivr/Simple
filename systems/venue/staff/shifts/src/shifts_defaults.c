#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct defaults_run {
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const staff_put_defaults *event;
    const shifts_line *lines;
} defaults_run;

static shifts_problem line_problem(const defaults_run *run, bool (*bad)(const defaults_run *, const shifts_line *),
                                   uint8_t reason) {
    shifts_problem problem = {0};
    for (unsigned index = 0; index < run->event->line_count; index++) {
        if (!bad(run, &run->lines[index])) continue;
        problem.reason = reason;
        problem.position = reason == STAFF_SHIFT_REASON_NO_POSITION ? run->lines[index].position : 0;
        return problem;
    }
    return problem;
}

static bool no_position(const defaults_run *run, const shifts_line *line) {
    return shifts_position_of(run->roster, line->position) == NULL;
}

static bool bad_count(const defaults_run *run, const shifts_line *line) {
    (void)run;
    return line->count == 0 || line->count > SHIFTS_DEFAULT_SHIFTS_CAP;
}

static bool bad_time(const defaults_run *run, const shifts_line *line) {
    (void)run;
    return !shifts_offset_ok(line->start_offset) || !shifts_offset_ok(line->end_offset);
}

static uint8_t series_problem(const defaults_run *run) {
    unsigned heads = 0;
    for (unsigned index = 0; index < run->event->line_count; index++) heads += run->lines[index].count;
    if (heads > SHIFTS_DEFAULT_SHIFTS_CAP) return STAFF_SHIFT_REASON_BAD_DEFAULTS;
    if (venue_calendar_series(run->calendar, run->event->series) == NULL) return STAFF_SHIFT_REASON_NO_SERIES;
    if (shifts_series_at(run->roster, run->event->series) == SHIFTS_NOT_FOUND &&
        shifts_free_series(run->roster) == SHIFTS_NOT_FOUND) {
        return STAFF_SHIFT_REASON_FULL_SERIES;
    }
    return 0;
}

static shifts_problem defaults_problem(const defaults_run *run) {
    shifts_problem problem = line_problem(run, no_position, STAFF_SHIFT_REASON_NO_POSITION);
    if (problem.reason == 0) problem = line_problem(run, bad_count, STAFF_SHIFT_REASON_BAD_DEFAULTS);
    if (problem.reason == 0) problem = line_problem(run, bad_time, STAFF_SHIFT_REASON_BAD_TIME);
    if (problem.reason == 0 && run->event->line_count != 0) problem.reason = series_problem(run);
    return problem;
}

static bool changes_defaults(const defaults_run *run) {
    const shifts_series *held = shifts_defaults_of(run->roster, run->event->series);
    if (run->event->line_count == 0) return held != NULL;
    if (held == NULL || held->n_lines != run->event->line_count) return true;
    return memcmp(held->line, run->lines, sizeof run->lines[0] * run->event->line_count) != 0;
}

static bool emit_defaults(ev_out *out, const defaults_run *run) {
    staff_defaults fact = {.line_count = run->event->line_count};
    uint32_t bytes = (uint32_t)(sizeof run->lines[0] * run->event->line_count);
    unsigned char *tail;
    memcpy(fact.series, run->event->series, STAFF_ID_BYTES);
    tail = shifts_emit_defaults_set(out, &fact, bytes);
    if (tail == NULL) return false;
    if (bytes > 0) memcpy(tail, run->lines, bytes);
    ev_commit(out);
    return true;
}

static void settle(ev_out *out, const defaults_run *run, const shifts_request *request) {
    shifts_problem problem = defaults_problem(run);
    if (problem.reason != 0) {
        (void)shifts_refuse(out, request, &problem);
    } else if (!changes_defaults(run)) {
        (void)shifts_answer(out, request, STAFF_OUTCOME_UNCHANGED, &problem);
    } else if (emit_defaults(out, run)) {
        (void)shifts_answer(out, request, STAFF_OUTCOME_CHANGED, &problem);
    }
}

static bool read_lines(const ev_view *view, const staff_put_defaults *event, shifts_line *lines) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (event->line_count > SHIFTS_LINES_CAP || bytes != event->line_count * sizeof lines[0]) return false;
    if (bytes > 0) memcpy(lines, tail, bytes);
    return true;
}

void shifts_on_put_defaults(const ev_view *view, const ev_head *head, const staff_put_defaults *event, ev_out *out) {
    defaults_run run = {.roster = shifts_read_roster(view), .calendar = shifts_read_calendar(view), .event = event};
    shifts_request request = {.call = &event->call, .subject = event->series,
                              .command = STAFF_SHIFT_COMMAND_PUT_DEFAULTS};
    shifts_line lines[SHIFTS_LINES_CAP];
    if (run.roster == NULL || run.calendar == NULL) return;
    if (!shifts_call_holds(&event->call)) {
        shifts_post_step(view, head, out);
        return;
    }
    if (!read_lines(view, event, lines)) {
        shifts_problem malformed = {.reason = STAFF_SHIFT_REASON_MALFORMED};
        (void)shifts_refuse(out, &request, &malformed);
        return;
    }
    run.lines = lines;
    settle(out, &run, &request);
}
