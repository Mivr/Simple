#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

typedef struct item_range {
    size_t offset;
    size_t total;
} item_range;

static size_t item_window(vm_model *model, item_range range, void (*item)(vm_model *, size_t)) {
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
    item_range range = {.offset = model->input.answered->offset, .total = events};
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
    view_shifts_vm_day(model, first);
    if (!one_night) {
        vm_text(model, " to ");
        view_shifts_vm_day(model, last);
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
            if (entry->state != SHIFTS_ENTRY_OPEN || !shifts_event_of(&reader, entry->identity, &event)) continue;
        if (event.state != SHIFTS_STATE_ORPHAN) continue;
        count = vm_view(model, &event);
            for (size_t line = 0; line < count; line++) {
            if (model->view[line].person != person) continue;
            if (first + *second < SHIFTS_EVENTS_CAP) model->mine[first + *second] = (shifts_person_shift){event, model->view[line]};
            (*second)++;
        }
    }
}

typedef struct person_walk {
    size_t first;
    size_t second;
    bool started;
} person_walk;

typedef struct person_query {
    uint32_t person;
    int32_t first_night;
    int32_t last_night;
    bool mine;
    bool upcoming;
    bool one_night;
} person_query;

static person_walk walking;

static void person_item(vm_model *model, size_t index) {
    if (index >= walking.first && !walking.started) {
        walking.started = true;
        vm_number(model, walking.second);
        vm_text(model, " more on events no longer in the calendar:\n");
    }
    vm_person_line(model, &model->mine[index]);
}

static void person_title(vm_model *model, size_t count, const person_query *query) {
    vm_number(model, count);
    vm_text(model, query->upcoming ? " upcoming" : "");
    vm_text(model, count == 1u ? " shift " : " shifts ");
    vm_text(model, query->mine ? "for " : "of ");
    vm_who(model, query->person);
    if (!query->upcoming) {
        vm_text(model, query->one_night ? " on " : " from ");
        view_shifts_vm_day(model, query->first_night);
    }
    if (!query->upcoming && !query->one_night) {
        vm_text(model, " to ");
        view_shifts_vm_day(model, query->last_night);
    }
    vm_text(model, ".\n");
}

static size_t nights_of(vm_model *model, const person_query *query, size_t found) {
    int64_t from = eutime_night_start_utc(query->first_night, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t until = eutime_night_start_utc(query->last_night + 1, VENUE_CALENDAR_UTC_OFFSET_S);
    size_t count = 0;
    for (size_t index = 0; index < found && index < SHIFTS_EVENTS_CAP; index++) {
        int64_t start = model->mine[index].event.start_utc;
        if (start >= from && start < until) model->mine[count++] = model->mine[index];
    }
    return count;
}

static size_t person_found(vm_model *model, const person_query *query) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    shifts_query window = {.person = query->person, .from_utc = model->input.now, .to_utc = INT64_MAX};
    if (!query->upcoming) {
        window.from_utc = eutime_night_start_utc(query->first_night, VENUE_CALENDAR_UTC_OFFSET_S) - 86400;
        window.to_utc = eutime_night_start_utc(query->last_night + 1, VENUE_CALENDAR_UTC_OFFSET_S) + 86400;
    }
    return shifts_of_person(&reader, &window, model->mine, SHIFTS_EVENTS_CAP);
}

static void person_pages(vm_model *model) {
    item_range range = {.offset = model->input.answered->offset, .total = walking.first + walking.second};
    size_t shown;
    if (range.total > SHIFTS_EVENTS_CAP) range.total = SHIFTS_EVENTS_CAP;
    shown = item_window(model, range, person_item);
    if (range.offset < range.total) vm_more(model, range.total - range.offset - shown, "shifts", range.offset + shown);
    vm_warning(model);
}

static void person_list(vm_model *model, const person_query *query) {
    size_t found = person_found(model, query);
    size_t count = found;
    walking = (person_walk){0};
    if (query->upcoming) {
        walking.first = found < SHIFTS_EVENTS_CAP ? found : SHIFTS_EVENTS_CAP;
        orphans_of(model, query->person, walking.first, &walking.second);
    } else {
        count = nights_of(model, query, found);
        walking.first = count;
    }
    person_title(model, count, query);
    person_pages(model);
}

void vm_lists(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    int32_t today = eutime_night(model->input.now, VENUE_CALENDAR_UTC_OFFSET_S);
    bool none = answered->target == STAFF_TARGET_NONE;
    bool night = answered->target == STAFF_TARGET_NIGHT;
    person_query query = {.person = answered->person, .first_night = answered->from_night, .last_night = answered->to_night,
                          .upcoming = none, .one_night = night};
    if (answered->call.ticket.tool == STAFF_TOOL_MY_SHIFTS) {
        query = (person_query){.person = answered->call.ticket.person, .mine = true, .upcoming = true};
        person_list(model, &query);
    } else if (answered->person != 0u) {
        person_list(model, &query);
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
