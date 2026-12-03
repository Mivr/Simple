#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

enum { ASK_SHIFTS_ENTRY_BYTES = 128 };

static const char ask_shifts_event_text[] = "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";

static const args_field ask_shifts_event_field = {.name = "event_id", .missing = ask_shifts_event_text,
                                                  .wrong = ask_shifts_event_text, .bad = NULL, .low = 0, .high = 0};

static const args_field ask_shifts_date_field = {.name = "date", .missing = NULL,
                                                 .wrong = "date must be a date YYYY-MM-DD", .bad = NULL, .low = 0,
                                                 .high = 0};

void ask_shifts_event_id(const ask_shifts_run *run, shifts_event *event) {
    uint8_t identity[STAFF_ID_BYTES];
    if (argtext_uuid(run->reader, &ask_shifts_event_field, identity) != ARGS_GIVEN) return;
    if (!shifts_event_of(&run->state, identity, event)) {
        args_fail(run->reader, "event_id: no such event in the calendar or in the shifts");
    }
}

static void ask_shifts_put_listed(core_buf_t *text, const shifts_event *event, bool first) {
    char storage[ASK_SHIFTS_ENTRY_BYTES];
    core_buf_t entry;
    (void)core_buf_init(&entry, storage, sizeof storage);
    if (!first) ask_shifts_put(&entry, "; ");
    ask_shifts_put_uuid(&entry, event->identity);
    core_buf_put_char(&entry, ' ');
    ask_shifts_put_event_name(&entry, event);
    core_buf_put_str(text, core_buf_str(&entry));
}

static void ask_shifts_several(const ask_shifts_run *run, size_t count, int32_t night) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    core_buf_put_u64(text, count);
    ask_shifts_put(text, " events on ");
    ask_shifts_put_day(text, night);
    ask_shifts_put(text, "; give event_id: ");
    for (size_t index = 0; index < count && index < ASK_SHIFTS_EVENTS_CAP; index++) {
        ask_shifts_put_listed(text, &run->scratch->events[index], index == 0u);
    }
}

static void ask_shifts_none_on(const ask_shifts_run *run, int32_t night) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    ask_shifts_put(text, "no event on ");
    ask_shifts_put_day(text, night);
}

static void ask_shifts_on_night(const ask_shifts_run *run, int32_t night, shifts_event *event) {
    venue_calendar_span span = {.from_utc = eutime_night_start_utc(night, VENUE_CALENDAR_UTC_OFFSET_S),
                                .to_utc = eutime_night_start_utc(night + 1, VENUE_CALENDAR_UTC_OFFSET_S)};
    size_t count = shifts_events_between(&run->state, &span, run->scratch->events, ASK_SHIFTS_EVENTS_CAP);
    if (count == 1u) {
        *event = run->scratch->events[0];
    } else if (count > 1u) {
        ask_shifts_several(run, count, night);
    } else {
        ask_shifts_none_on(run, night);
    }
}

void ask_shifts_event(const ask_shifts_run *run, shifts_event *event) {
    bool by_identity = ask_shifts_given(run, "event_id");
    bool by_date = ask_shifts_given(run, "date");
    int32_t night = 0;
    if (args_failing(run->reader)) return;
    if (by_identity && by_date) {
        args_fail(run->reader, "give event_id or date, not both");
    } else if (by_identity) {
        ask_shifts_event_id(run, event);
    } else if (!by_date) {
        args_fail(run->reader, "give event_id or date");
    } else if (argday_day_1970(run->reader, &ask_shifts_date_field, &night) == ARGS_GIVEN) {
        ask_shifts_on_night(run, night, event);
    }
}

static size_t ask_shifts_chosen_count(const ask_shifts_run *run) {
    size_t given = 0;
    given += ask_shifts_given(run, "series_id") ? 1u : 0u;
    given += ask_shifts_given(run, "event_id") ? 1u : 0u;
    given += ask_shifts_given(run, "date") ? 1u : 0u;
    return given;
}

void ask_shifts_selector(const ask_shifts_run *run, ask_shifts_selection *selection) {
    static const uint8_t zero[STAFF_ID_BYTES] = {0};
    size_t given = ask_shifts_chosen_count(run);
    shifts_event event;
    if (args_failing(run->reader) || given == 0u) return;
    selection->chosen = true;
    if (given > 1u) {
        args_fail(run->reader, "give only one of series_id, event_id and date");
    } else if (ask_shifts_given(run, "series_id")) {
        ask_shifts_series(run, selection->series);
    } else {
        memset(&event, 0, sizeof event);
        ask_shifts_event(run, &event);
        if (args_failing(run->reader)) return;
        if (memcmp(event.series, zero, STAFF_ID_BYTES) == 0) args_fail(run->reader, "the event has no series");
        memcpy(selection->series, event.series, STAFF_ID_BYTES);
        memcpy(selection->event, event.identity, STAFF_ID_BYTES);
    }
}
