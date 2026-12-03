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

static void taken_text(vm_model *model, const vm_refusal *refusal) {
    if (model->input.answered->call.ticket.tool != STAFF_TOOL_REMOVE_SHIFT) {
        vm_key(model, refusal->position, refusal->slot);
        vm_text(model, " is taken by ");
        vm_who(model, refusal->person);
    } else {
        vm_who(model, refusal->person);
        vm_text(model, " is on ");
        vm_key(model, refusal->position, refusal->slot);
    }
    vm_text(model, "; unassign it first.");
}

static bool named_reason(vm_model *model, const vm_refusal *refusal) {
    if (refusal->reason == 9u) {
        vm_text(model, "position ");
        vm_number(model, refusal->position);
        vm_text(model, " does not exist.");
    } else if (refusal->reason == 10u) {
        vm_text(model, "this event has no ");
        vm_key(model, refusal->position, refusal->slot);
        vm_text(model, ".");
    } else if (refusal->reason == 11u) {
        vm_text(model, "person #");
        vm_number(model, refusal->person);
        vm_text(model, " is unknown or not active.");
    } else {
        return false;
    }
    return true;
}

void vm_reason(vm_model *model, const vm_refusal *refusal) {
    uint8_t reason = refusal->reason;
    if (named_reason(model, refusal)) return;
    if (reason == 12u) {
        vm_who(model, refusal->person);
        vm_text(model, " is already on ");
        vm_key(model, refusal->position, refusal->slot);
        vm_text(model, " of this event.");
    } else if (reason == 13u) {
        taken_text(model, refusal);
    } else {
        vm_text(model, reason < 19u && plain[reason] != NULL ? plain[reason] : "the command was malformed.");
    }
}

static void refused(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    vm_refusal refusal = {.person = answered->person, .reason = answered->reason, .position = answered->position,
                          .slot = answered->slot};
    vm_text(model, "Refused: ");
    vm_reason(model, &refusal);
    vm_text(model, "\n");
}

static void note_line(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    uint8_t outcome = answered->note_outcome;
    vm_refusal refusal = {.reason = answered->note_reason, .position = answered->position, .slot = answered->slot};
    if (outcome == 1u) vm_text(model, "Note set.\n");
    if (outcome == 2u) vm_text(model, "Note cleared.\n");
    if (outcome > 4u) vm_text(model, "Note not set: the change could not be recorded.\n");
    if (outcome != 4u) return;
    vm_text(model, "Note refused: ");
    vm_reason(model, &refusal);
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

static bool held_shift(vm_model *model, const shifts_event *event, const vm_refusal *place, shifts_shift *found) {
    size_t count = vm_view(model, event);
    for (size_t index = 0; index < count; index++) {
        if (model->view[index].position != place->position || model->view[index].slot != place->slot) continue;
        *found = model->view[index];
        return true;
    }
    return false;
}

static size_t others_of(vm_model *model, const shifts_event *event, const shifts_shift *found) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    shifts_query query = {.person = found->person, .from_utc = found->start_utc, .to_utc = found->end_utc};
    size_t count = shifts_of_person(&reader, &query, model->mine, SHIFTS_EVENTS_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < count && index < SHIFTS_EVENTS_CAP; index++) {
        if (memcmp(model->mine[index].event.identity, event->identity, 16) != 0) model->mine[kept++] = model->mine[index];
    }
    return kept;
}

static void overlaps(vm_model *model, const shifts_event *event, uint8_t position, uint8_t slot) {
    shifts_shift found = {0};
    vm_refusal place = {.position = position, .slot = slot};
    size_t kept;
    size_t shown = 0;
    if (!held_shift(model, event, &place, &found) || found.person == 0u) return;
    if (event->state == SHIFTS_STATE_ORPHAN) return;
    kept = others_of(model, event, &found);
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

typedef struct {
    const venue_calendar_entry *found[VIEW_SHIFTS_FOUND_CAP];
    size_t count;
} follow_set;

static follow_set following;

static void follow_load(vm_model *model) {
    venue_calendar_span span = {.from_utc = model->input.now, .to_utc = model->input.now + (int64_t)366 * 86400};
    size_t total = venue_calendar_events_between(model->input.calendar, &span, following.found, VIEW_SHIFTS_FOUND_CAP);
    following.count = total < VIEW_SHIFTS_FOUND_CAP ? total : VIEW_SHIFTS_FOUND_CAP;
}

static size_t kept_count(vm_model *model, const shifts_event *event) {
    size_t kept = 0;
    for (size_t line = vm_view(model, event); line > 0; line--) kept += model->view[line - 1u].source == SHIFTS_KEPT ? 1u : 0u;
    return kept;
}

static void kept_line(vm_model *model, const shifts_event *event, const shifts_shift *shift) {
    vm_text(model, "  ");
    vm_day(model, eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    vm_text(model, " | ");
    vm_ename(model, event);
    vm_text(model, " | event ");
    vm_uuid(model, event->identity);
    vm_text(model, " | ");
    vm_key(model, shift->position, shift->slot);
    vm_text(model, " | ");
    vm_who(model, shift->person);
    vm_text(model, "\n");
}

static size_t kept_lines(vm_model *model, const shifts_event *event, bool *cut) {
    size_t shown = 0;
    size_t lines = vm_view(model, event);
    shifts_shift copy[SHIFTS_PER_EVENT];
    memcpy(copy, model->view, sizeof copy);
    for (size_t line = 0; line < lines && !*cut; line++) {
        size_t mark = model->used;
        if (copy[line].source != SHIFTS_KEPT) continue;
        kept_line(model, event, &copy[line]);
        *cut = !vm_fits(model);
        if (*cut) model->used = mark;
        shown += *cut ? 0u : 1u;
    }
    return shown;
}

static void followers(vm_model *model) {
    size_t planned = 0;
    size_t kept = 0;
    size_t shown = 0;
    bool cut = false;
    shifts_event event;
    follow_load(model);
    for (size_t index = 0; index < following.count; index++) {
        if (!follows(model, following.found[index], &event)) continue;
        planned++;
        kept += kept_count(model, &event);
    }
    vm_number(model, planned);
    vm_text(model, planned == 1u ? " planned event of this series follows it.\n" : " planned events of this series follow it.\n");
    if (kept == 0u) return;
    vm_text(model, "Kept outside the set:\n");
    for (size_t index = 0; index < following.count && !cut; index++) {
        if (follows(model, following.found[index], &event)) shown += kept_lines(model, &event, &cut);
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
