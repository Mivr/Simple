#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

static const char *const plain[19] = {
    [2] = "there are 32 positions already; change one with set_position and its id.",
    [3] = "64 series have default shifts already; clear one with an empty list.",
    [4] = "the shift store is full (704 events).",
    [5] = "this event has 16 shifts already.",
    [6] = "the note store is full (512 notes); clear notes with an empty note.",
    [7] = "the event is not in the calendar.",
    [8] = "the series is not in the calendar.",
    [14] = "the shift must end after it starts and lie within a day of the event.",
    [15] = "pay must be from 0 to 1000000 cents.",
    [16] = "the text is not allowed.",
    [17] = "a position with that name exists already.",
    [18] = "a default set holds at most 12 shifts in 12 lines.",
};

void vm_reason(vm_model *model, uint8_t reason, uint8_t position, uint8_t slot, uint32_t person) {
    bool remove = model->input.answered->call.ticket.tool == STAFF_TOOL_REMOVE_SHIFT;
    if (reason == 9u) {
        vm_text(model, "position ");
        vm_number(model, position);
        vm_text(model, " does not exist.");
    } else if (reason == 10u) {
        vm_text(model, "this event has no ");
        vm_key(model, position, slot);
        vm_text(model, ".");
    } else if (reason == 11u) {
        vm_text(model, "person #");
        vm_number(model, person);
        vm_text(model, " is unknown or not active.");
    } else if (reason == 12u) {
        vm_who(model, person);
        vm_text(model, " is already on ");
        vm_key(model, position, slot);
        vm_text(model, " of this event.");
    } else if (reason == 13u) {
        if (!remove) {
            vm_key(model, position, slot);
            vm_text(model, " is taken by ");
            vm_who(model, person);
        } else {
            vm_who(model, person);
            vm_text(model, " is on ");
            vm_key(model, position, slot);
        }
        vm_text(model, "; unassign it first.");
    } else {
        vm_text(model, reason < 19u && plain[reason] != NULL ? plain[reason] : "the command was malformed.");
    }
}

static void refused(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    vm_text(model, "Refused: ");
    vm_reason(model, answered->reason, answered->position, answered->slot, answered->person);
    vm_text(model, "\n");
}

static void note_line(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    uint8_t outcome = answered->note_outcome;
    if (outcome == 1u) vm_text(model, "Note set.\n");
    if (outcome == 2u) vm_text(model, "Note cleared.\n");
    if (outcome > 4u) vm_text(model, "Note not set: the change could not be recorded.\n");
    if (outcome != 4u) return;
    vm_text(model, "Note refused: ");
    vm_reason(model, answered->note_reason, answered->position, answered->slot, 0);
    vm_text(model, "\n");
}

static void overlap_line(vm_model *model, const shifts_person_shift *item) {
    vm_text(model, "Overlap: ");
    vm_who(model, item->shift.person);
    vm_text(model, " is also on ");
    vm_key(model, item->shift.position, item->shift.slot);
    vm_text(model, " ");
    vm_hm(model, item->shift.start_utc);
    vm_text(model, "-");
    vm_hm(model, item->shift.end_utc);
    vm_text(model, " at ");
    vm_ename(model, &item->event);
    vm_text(model, " on ");
    vm_day(model, eutime_night(item->event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    vm_text(model, " (event ");
    vm_uuid(model, item->event.identity);
    vm_text(model, ").\n");
}

static void overlaps(vm_model *model, const shifts_event *event, uint8_t position, uint8_t slot) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    size_t count = vm_view(model, event);
    shifts_shift found = {0};
    size_t kept = 0;
    size_t shown = 0;
    bool seen = false;
    for (size_t index = 0; index < count; index++) {
        if (model->view[index].position == position && model->view[index].slot == slot) {
            found = model->view[index];
            seen = true;
        }
    }
    if (!seen || found.person == 0u || event->state == SHIFTS_STATE_ORPHAN) return;
    count = shifts_of_person(&reader, &(shifts_query){found.person, found.start_utc, found.end_utc}, model->mine, SHIFTS_EVENTS_CAP);
    for (size_t index = 0; index < count && index < SHIFTS_EVENTS_CAP; index++) {
        if (memcmp(model->mine[index].event.identity, event->identity, 16) != 0) model->mine[kept++] = model->mine[index];
    }
    for (; shown < kept; shown++) {
        size_t mark = model->used;
        overlap_line(model, &model->mine[shown]);
        if (!vm_fits(model)) {
            model->used = mark;
            break;
        }
    }
    if (shown >= kept) return;
    vm_text(model, "More not shown: ");
    vm_count(model, kept - shown, "overlap", "overlaps");
    vm_text(model, "; list_shifts with person shows them.\n");
}

static void event_after(vm_model *model, bool with_overlaps) {
    const staff_answered_shifts *answered = model->input.answered;
    shifts_event event = vm_event(model, answered->event);
    vm_block(model, &event);
    if (with_overlaps) overlaps(model, &event, answered->position, answered->slot);
    vm_warning(model);
}

static void assign_like(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    uint16_t tool = answered->call.ticket.tool;
    bool changed = answered->outcome == STAFF_OUTCOME_CHANGED;
    if (tool == STAFF_TOOL_ASSIGN_SHIFT) {
        vm_text(model, changed ? "Assigned " : "Unchanged: ");
        vm_who(model, answered->person);
        vm_text(model, changed ? " to " : " is already on ");
        vm_key(model, answered->position, answered->slot);
        vm_text(model, ".\n");
    } else if (tool == STAFF_TOOL_ADD_SHIFT) {
        vm_text(model, "Added ");
        vm_key(model, answered->position, answered->slot);
        vm_text(model, ".\n");
    }
    if (tool == STAFF_TOOL_ASSIGN_SHIFT || tool == STAFF_TOOL_ADD_SHIFT) note_line(model);
    event_after(model, tool == STAFF_TOOL_ASSIGN_SHIFT ? answered->slot != 0u : (tool == STAFF_TOOL_ADD_SHIFT && answered->person != 0u));
}

static void unassign_or_remove(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    if (answered->call.ticket.tool == STAFF_TOOL_REMOVE_SHIFT) {
        vm_text(model, "Removed ");
        vm_key(model, answered->position, answered->slot);
        vm_text(model, ".\n");
    } else if (answered->outcome == STAFF_OUTCOME_CHANGED) {
        vm_text(model, "Unassigned ");
        vm_who(model, answered->person);
        vm_text(model, " from ");
        vm_key(model, answered->position, answered->slot);
        vm_text(model, ".\n");
    } else {
        vm_text(model, "Unchanged: ");
        vm_key(model, answered->position, answered->slot);
        vm_text(model, " was already open.\n");
    }
    event_after(model, false);
}

static void series_name(vm_model *model, const uint8_t series[16]) {
    static const uint8_t zero[16] = {0};
    core_str_t name = venue_calendar_series_name(model->input.calendar, series);
    if (memcmp(series, zero, 16) == 0) {
        vm_text(model, "none");
        return;
    }
    if (name.len == 0) {
        vm_text(model, "(no name)");
    } else {
        vm_put(model, name.ptr, name.len);
    }
    vm_text(model, " (series ");
    vm_uuid(model, series);
    vm_text(model, ")");
}

static bool follows(const vm_model *model, const venue_calendar_entry *entry, shifts_event *event) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    uint8_t series[16];
    if (entry->core.brand == 0u || !venue_calendar_event_series(model->input.calendar, entry->core.event_id, series)) return false;
    if (memcmp(series, model->input.answered->series, 16) != 0) return false;
    return shifts_event_of(&reader, entry->core.event_id, event) && event->state == SHIFTS_STATE_PLANNED;
}

static void followers(vm_model *model) {
    const venue_calendar_entry *found[VIEW_SHIFTS_FOUND_CAP];
    venue_calendar_span span = {.from_utc = model->input.now, .to_utc = model->input.now + (int64_t)366 * 86400};
    size_t total = venue_calendar_events_between(model->input.calendar, &span, found, VIEW_SHIFTS_FOUND_CAP);
    size_t count = total < VIEW_SHIFTS_FOUND_CAP ? total : VIEW_SHIFTS_FOUND_CAP;
    size_t planned = 0;
    size_t kept = 0;
    size_t shown = 0;
    bool cut = false;
    shifts_event event;
    for (size_t index = 0; index < count; index++) {
        if (!follows(model, found[index], &event)) continue;
        planned++;
        for (size_t line = vm_view(model, &event); line > 0; line--) kept += model->view[line - 1u].source == SHIFTS_KEPT ? 1u : 0u;
    }
    vm_number(model, planned);
    vm_text(model, planned == 1u ? " planned event of this series follows it.\n" : " planned events of this series follow it.\n");
    if (kept == 0u) return;
    vm_text(model, "Kept outside the set:\n");
    for (size_t index = 0; index < count && !cut; index++) {
        if (!follows(model, found[index], &event)) continue;
        for (size_t line = 0, lines = vm_view(model, &event); line < lines && !cut; line++) {
            shifts_shift shift = model->view[line];
            size_t mark = model->used;
            if (shift.source != SHIFTS_KEPT) continue;
            vm_text(model, "  ");
            vm_day(model, eutime_night(event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
            vm_text(model, " | ");
            vm_ename(model, &event);
            vm_text(model, " | event ");
            vm_uuid(model, event.identity);
            vm_text(model, " | ");
            vm_key(model, shift.position, shift.slot);
            vm_text(model, " | ");
            vm_who(model, shift.person);
            vm_text(model, "\n");
            cut = !vm_fits(model);
            if (cut) model->used = mark;
            shown += cut ? 0u : 1u;
        }
    }
    if (shown == kept) return;
    vm_text(model, "More not shown: ");
    vm_count(model, kept - shown, "kept shift", "kept shifts");
    vm_text(model, "; list_shifts with from_date and to_date shows them.\n");
}

static void set_defaults(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    const shifts_series *held = shifts_defaults_of(model->input.roster, answered->series);
    bool changed = answered->outcome == STAFF_OUTCOME_CHANGED;
    if (held == NULL) {
        vm_text(model, changed ? "Cleared the default shifts of " : "Unchanged: ");
    } else {
        vm_text(model, changed ? "Set the default shifts of " : "Unchanged: the default shifts of ");
    }
    series_name(model, answered->series);
    vm_text(model, changed ? ".\n" : (held == NULL ? " has no default shifts.\n" : " are already these.\n"));
    if (held != NULL) vm_defaults(model, held);
    followers(model);
    vm_warning(model);
}

static void set_position(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    const shifts_position *held = &model->input.roster->position[answered->position - 1u];
    if (answered->outcome != STAFF_OUTCOME_CHANGED) {
        vm_text(model, "Unchanged: position ");
    } else {
        vm_text(model, answered->holder != 0u ? "Added position " : "Changed position ");
    }
    vm_put(model, held->name, memchr(held->name, 0, 24) == NULL ? 24u : (size_t)((const char *)memchr(held->name, 0, 24) - held->name));
    vm_text(model, " (id ");
    vm_number(model, held->number);
    vm_text(model, ").\n");
    vm_position_line(model, held);
    vm_warning(model);
}

void vm_writes(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    uint16_t tool = answered->call.ticket.tool;
    if (answered->outcome == STAFF_OUTCOME_REFUSED) {
        refused(model);
        model->is_error = true;
    } else if (tool == STAFF_TOOL_SET_DEFAULT_SHIFTS) {
        set_defaults(model);
    } else if (tool == STAFF_TOOL_SET_POSITION) {
        set_position(model);
    } else if (tool == STAFF_TOOL_UNASSIGN_SHIFT || tool == STAFF_TOOL_REMOVE_SHIFT) {
        unassign_or_remove(model);
    } else {
        assign_like(model);
    }
}
