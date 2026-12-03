#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char *const ask_shifts_list_names[] = {"series_id", "event_id", "date", "offset"};

static const args_keys ask_shifts_list_keys = {.names = ask_shifts_list_names, .count = 4,
                                               .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                               .after = "; the arguments are series_id, event_id, date, offset"};

static const char *const ask_shifts_set_names[] = {"series_id", "event_id", "date", "shifts"};

static const args_keys ask_shifts_set_keys = {.names = ask_shifts_set_names, .count = 4,
                                              .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                              .after = "; the arguments are series_id, event_id, date, shifts"};

void ask_shifts_list_default_shifts(const ask_shifts_run *run) {
    staff_answered_shifts answered;
    ask_shifts_selection selection;
    memset(&answered, 0, sizeof answered);
    memset(&selection, 0, sizeof selection);
    if (!ask_shifts_begin(run, &ask_shifts_list_keys)) return;
    ask_shifts_selector(run, &selection);
    ask_shifts_offset(run, &answered.offset);
    if (ask_shifts_refused(run)) return;
    if (selection.chosen) {
        answered.target = STAFF_TARGET_EVENT;
        memcpy(answered.series, selection.series, STAFF_ID_BYTES);
        memcpy(answered.event, selection.event, STAFF_ID_BYTES);
    }
    ask_shifts_read(run, &answered);
}

static void ask_shifts_send_defaults(const ask_shifts_run *run, const uint8_t series[STAFF_ID_BYTES],
                                     const staff_request_line *lines, uint16_t count) {
    staff_put_defaults put;
    unsigned char *tail = NULL;
    uint32_t tail_bytes = (uint32_t)count * STAFF_REQUEST_LINE_BYTES;
    memset(&put, 0, sizeof put);
    put.call = *run->call;
    memcpy(put.series, series, STAFF_ID_BYTES);
    put.line_count = count;
    tail = ask_shifts_emit_staff_shifts_put_defaults(run->out, &put, tail_bytes);
    if (tail == NULL) return;
    if (tail_bytes > 0u) memcpy(tail, lines, tail_bytes);
    ev_commit(run->out);
}

void ask_shifts_set_default_shifts(const ask_shifts_run *run) {
    ask_shifts_selection selection;
    staff_request_line lines[STAFF_LINES_MAX];
    uint16_t count = 0;
    memset(&selection, 0, sizeof selection);
    memset(lines, 0, sizeof lines);
    if (!ask_shifts_begin(run, &ask_shifts_set_keys)) return;
    ask_shifts_selector(run, &selection);
    if (!selection.chosen) args_fail(run->reader, "give series_id, event_id or date");
    ask_shifts_lines(run, lines, &count);
    if (ask_shifts_refused(run)) return;
    ask_shifts_send_defaults(run, selection.series, lines, count);
}
