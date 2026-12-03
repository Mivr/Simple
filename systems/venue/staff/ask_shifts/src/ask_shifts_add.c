#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char *const ask_shifts_add_names[] = {"event_id",   "date",     "position",  "person",
                                                   "start_time", "end_time", "pay_cents", "note"};

static const args_keys ask_shifts_add_keys = {
    .names = ask_shifts_add_names, .count = 8, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
    .after = "; the arguments are event_id, date, position, person, start_time, end_time, pay_cents, note"};

static const char *const ask_shifts_remove_names[] = {"event_id", "date", "position", "slot"};

static const args_keys ask_shifts_remove_keys = {.names = ask_shifts_remove_names, .count = 4,
                                                 .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                                 .after = "; the arguments are event_id, date, position, slot"};

static void ask_shifts_default_offsets(const ask_shifts_run *run, ask_shifts_shift_args *args) {
    const shifts_series *defaults = shifts_defaults_of(run->state.roster, args->event.series);
    if (args->event.state != SHIFTS_STATE_PLANNED || defaults == NULL) return;
    if (args->event.start_utc < defaults->since_utc) return;
    for (size_t index = 0; index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        if (defaults->line[index].position != args->position) continue;
        args->current_start = defaults->line[index].start_offset;
        args->current_end = defaults->line[index].end_offset;
        return;
    }
}

void ask_shifts_add_shift(const ask_shifts_run *run) {
    ask_shifts_shift_args args;
    memset(&args, 0, sizeof args);
    if (!ask_shifts_begin(run, &ask_shifts_add_keys)) return;
    ask_shifts_event(run, &args.event);
    ask_shifts_position(run, true, &args.position);
    ask_shifts_person(run, false, &args.person);
    ask_shifts_extras_of(run, &args.extras);
    if (ask_shifts_refused(run)) return;
    ask_shifts_default_offsets(run, &args);
    ask_shifts_send_shift(run, STAFF_SHIFTS_ADD, &args);
}

void ask_shifts_remove_shift(const ask_shifts_run *run) {
    ask_shifts_shift_args args;
    size_t count = 0;
    memset(&args, 0, sizeof args);
    if (!ask_shifts_begin(run, &ask_shifts_remove_keys)) return;
    ask_shifts_event(run, &args.event);
    ask_shifts_position(run, true, &args.position);
    ask_shifts_slot(run, &args.slot);
    if (ask_shifts_refused(run)) return;
    if (args.slot == 0u) {
        count = ask_shifts_view(run, &args.event);
        args.slot = ask_shifts_open_slot(run, count, args.position, true);
        if (args.slot == 0u) ask_shifts_no_open(run, args.position);
    }
    if (ask_shifts_refused(run)) return;
    ask_shifts_send_key(run, STAFF_SHIFTS_REMOVE, &args);
}
