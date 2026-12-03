#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

typedef struct {
    size_t offset;
    size_t total;
} window;

static size_t item_window(vm_model *model, window range, void (*item)(vm_model *, size_t)) {
    size_t index = range.offset;
    for (; index < range.total; index++) {
        size_t mark = model->used;
        item(model, index);
        if (!vm_fits(model)) {
            model->used = mark;
            break;
        }
    }
    return index > range.offset ? index - range.offset : 0u;
}

static void event_item(vm_model *model, size_t index) {
    shifts_event event = model->events[index];
    vm_block(model, &event);
}

static void totals(vm_model *model, size_t events) {
    uint64_t shifts = 0;
    uint64_t open = 0;
    for (size_t index = 0; index < events; index++) {
        shifts_event event = model->events[index];
        size_t count = vm_view(model, &event);
        shifts += count;
        for (size_t line = 0; line < count; line++) open += model->view[line].person == 0u ? 1u : 0u;
    }
    vm_text(model, ", ");
    vm_count(model, shifts, "shift", "shifts");
    vm_text(model, ", ");
    vm_number(model, open);
    vm_text(model, " open.\n");
}

static void blocks(vm_model *model, size_t events, size_t total) {
    window range = {.offset = model->input.answered->offset, .total = events};
    size_t shown;
    totals(model, events);
    shown = item_window(model, range, event_item);
    if (range.offset < total) vm_more(model, total - range.offset - shown, "events", range.offset + shown);
    vm_warning(model);
}

static void event_list(vm_model *model, int32_t first, int32_t last, bool one_night) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    venue_calendar_span span = {.from_utc = eutime_night_start_utc(first, VENUE_CALENDAR_UTC_OFFSET_S),
                                .to_utc = eutime_night_start_utc(last + 1, VENUE_CALENDAR_UTC_OFFSET_S)};
    size_t total = shifts_events_between(&reader, &span, model->events, VIEW_SHIFTS_EVENTS_CAP);
    vm_count(model, total, "event", "events");
    vm_text(model, one_night ? " on " : " from ");
    vm_day(model, first);
    if (!one_night) {
        vm_text(model, " to ");
        vm_day(model, last);
    }
    blocks(model, total < VIEW_SHIFTS_EVENTS_CAP ? total : VIEW_SHIFTS_EVENTS_CAP, total);
}

static void orphans_of(vm_model *model, uint32_t person, size_t first, size_t *second) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    *second = 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &model->input.roster->event[index];
        shifts_event event;
        size_t count;
        shifts_shift copy[SHIFTS_PER_EVENT];
        if (entry->state != SHIFTS_ENTRY_OPEN || !shifts_event_of(&reader, entry->identity, &event)) continue;
        if (event.state != SHIFTS_STATE_ORPHAN) continue;
        count = vm_view(model, &event);
        memcpy(copy, model->view, sizeof copy);
        for (size_t line = 0; line < count; line++) {
            if (copy[line].person != person) continue;
            if (first + *second < SHIFTS_EVENTS_CAP) model->mine[first + *second] = (shifts_person_shift){event, copy[line]};
            (*second)++;
        }
    }
}

typedef struct {
    size_t first;
    size_t second;
    bool started;
} person_walk;

static person_walk walking;

static void person_item(vm_model *model, size_t index) {
    if (index >= walking.first && !walking.started) {
        walking.started = true;
        vm_number(model, walking.second);
        vm_text(model, " more on events no longer in the calendar:\n");
    }
    vm_person_line(model, &model->mine[index]);
}

static void person_title(vm_model *model, size_t count, uint32_t person, const char *word, bool upcoming) {
    vm_number(model, count);
    vm_text(model, upcoming ? " upcoming" : "");
    vm_text(model, count == 1u ? " shift " : " shifts ");
    vm_text(model, word);
    vm_text(model, " ");
    vm_who(model, person);
}

void vm_person_list(vm_model *model, uint32_t person, bool mine, int32_t first_night, int32_t last_night, bool upcoming, bool one_night) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    int64_t from = eutime_night_start_utc(first_night, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t to = eutime_night_start_utc(last_night + 1, VENUE_CALENDAR_UTC_OFFSET_S);
    shifts_query query = {.person = person, .from_utc = upcoming ? model->input.now : from - 86400,
                          .to_utc = upcoming ? INT64_MAX : to + 86400};
    size_t found = shifts_of_person(&reader, &query, model->mine, SHIFTS_EVENTS_CAP);
    size_t count = 0;
    walking = (person_walk){0};
    if (upcoming) {
        count = found;
        walking.first = found < SHIFTS_EVENTS_CAP ? found : SHIFTS_EVENTS_CAP;
        orphans_of(model, person, walking.first, &walking.second);
    } else {
        for (size_t index = 0; index < found && index < SHIFTS_EVENTS_CAP; index++) {
            if (model->mine[index].event.start_utc >= from && model->mine[index].event.start_utc < to) model->mine[count++] = model->mine[index];
        }
        walking.first = count;
    }
    person_title(model, count, person, mine ? "for" : "of", upcoming);
    if (!upcoming) {
        vm_text(model, one_night ? " on " : " from ");
        vm_day(model, first_night);
        if (!one_night) {
            vm_text(model, " to ");
            vm_day(model, last_night);
        }
    }
    vm_text(model, ".\n");
    {
        window range = {.offset = model->input.answered->offset, .total = walking.first + walking.second};
        size_t shown;
        if (range.total > SHIFTS_EVENTS_CAP) range.total = SHIFTS_EVENTS_CAP;
        shown = item_window(model, range, person_item);
        if (range.offset < range.total) vm_more(model, range.total - range.offset - shown, "shifts", range.offset + shown);
        vm_warning(model);
    }
}

void vm_lists(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    int32_t today = eutime_night(model->input.now, VENUE_CALENDAR_UTC_OFFSET_S);
    bool none = answered->target == STAFF_TARGET_NONE;
    bool night = answered->target == STAFF_TARGET_NIGHT;
    if (answered->call.ticket.tool == STAFF_TOOL_MY_SHIFTS) {
        vm_person_list(model, answered->call.ticket.person, true, 0, 0, true, false);
    } else if (answered->person != 0u) {
        vm_person_list(model, answered->person, false, answered->from_night, answered->to_night, none, night);
    } else if (answered->target == STAFF_TARGET_EVENT) {
        model->events[0] = vm_event(model, answered->event);
        vm_text(model, "1 event");
        blocks(model, 1, 1);
    } else if (none) {
        event_list(model, today, today + 6, false);
    } else {
        event_list(model, answered->from_night, answered->to_night, night);
    }
}
