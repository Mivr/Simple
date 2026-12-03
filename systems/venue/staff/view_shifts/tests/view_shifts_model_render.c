#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

static void broken(vm_model *model) {
    uint16_t tool = model->input.answered->call.ticket.tool;
    bool reads = tool == STAFF_TOOL_LIST_SHIFTS || tool == STAFF_TOOL_MY_SHIFTS || tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS ||
                 tool == STAFF_TOOL_LIST_POSITIONS || tool > STAFF_TOOL_SET_POSITION;
    model->used = 0;
    model->is_error = true;
    vm_text(model, reads ? "the staff data is not available\n" : "the change could not be recorded\n");
}

static bool allowed(uint16_t tool, uint8_t outcome) {
    switch (tool) {
        case STAFF_TOOL_LIST_SHIFTS:
        case STAFF_TOOL_MY_SHIFTS:
        case STAFF_TOOL_LIST_DEFAULT_SHIFTS:
        case STAFF_TOOL_LIST_POSITIONS: return outcome == STAFF_OUTCOME_READ;
        case STAFF_TOOL_ADD_SHIFT:
        case STAFF_TOOL_REMOVE_SHIFT: return outcome == STAFF_OUTCOME_CHANGED || outcome == STAFF_OUTCOME_REFUSED;
        default: return outcome >= STAFF_OUTCOME_CHANGED && outcome <= STAFF_OUTCOME_REFUSED;
    }
}

static bool nights_hold(const staff_answered_shifts *answered) {
    int64_t first = answered->from_night;
    int64_t last = answered->to_night;
    if (first < 0 || last < 0 || first > VIEW_SHIFTS_NIGHT_MAX || last > VIEW_SHIFTS_NIGHT_MAX) return false;
    if (answered->target == STAFF_TARGET_NIGHT) return first == last;
    return last >= first && last - first <= 30;
}

static bool list_holds(const vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    shifts_event event;
    if (answered->target > STAFF_TARGET_LAST) return false;
    if (answered->target == STAFF_TARGET_EVENT) return answered->person == 0u && shifts_event_of(&reader, answered->event, &event);
    return answered->target == STAFF_TARGET_NONE || nights_hold(answered);
}

static bool arguments_hold(const vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    uint16_t tool = answered->call.ticket.tool;
    if (answered->outcome == STAFF_OUTCOME_REFUSED) return true;
    if (tool == STAFF_TOOL_MY_SHIFTS) return answered->call.ticket.person != 0u;
    if (tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS) return answered->target <= STAFF_TARGET_LAST;
    if (tool == STAFF_TOOL_LIST_SHIFTS) return list_holds(model);
    if (tool != STAFF_TOOL_SET_POSITION) return true;
    return answered->position >= 1u && answered->position <= 32u &&
           model->input.roster->position[answered->position - 1u].number == answered->position;
}

static void masked_tail(vm_model *model) {
    for (uint32_t index = 0; index < model->input.tail_bytes; index++) {
        unsigned char byte = model->input.tail[index];
        char shown = (char)(byte < 0x20u || byte == 0x7Fu ? '?' : byte);
        vm_put(model, &shown, 1);
    }
    vm_text(model, "\n");
}

static void positions(vm_model *model) {
    uint64_t count = 0;
    for (unsigned number = 1; number <= 32u; number++) count += model->input.roster->position[number - 1u].number == number ? 1u : 0u;
    vm_count(model, count, "position.", "positions.");
    vm_text(model, "\n");
    for (unsigned number = 1; number <= 32u; number++) {
        if (model->input.roster->position[number - 1u].number == number) vm_position_line(model, &model->input.roster->position[number - 1u]);
    }
}

static void chosen_series(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    const shifts_series *held = shifts_defaults_of(model->input.roster, answered->series);
    static const uint8_t zero[16] = {0};
    core_str_t name = venue_calendar_series_name(model->input.calendar, answered->series);
    if (held != NULL) {
        vm_text(model, "1 series with default shifts.\n");
        vm_defaults(model, held);
        return;
    }
    vm_text(model, "0 series with default shifts: ");
    if (memcmp(answered->series, zero, 16) == 0) {
        vm_text(model, "none");
    } else {
        if (name.len == 0) vm_text(model, "(no name)");
        if (name.len != 0) vm_put(model, name.ptr, name.len);
        vm_text(model, " (series ");
        vm_uuid(model, answered->series);
        vm_text(model, ")");
    }
    vm_text(model, " has none.\n");
}

static void all_series(vm_model *model) {
    const staff_answered_shifts *answered = model->input.answered;
    static const shifts_series *list[SHIFTS_SERIES_CAP];
    size_t total = shifts_default_series(model->input.roster, list, SHIFTS_SERIES_CAP);
    size_t count = total < SHIFTS_SERIES_CAP ? total : SHIFTS_SERIES_CAP;
    size_t index = answered->offset;
    vm_number(model, total);
    vm_text(model, " series with default shifts.\n");
    for (; index < count; index++) {
        size_t mark = model->used;
        vm_defaults(model, list[index]);
        if (!vm_fits(model)) {
            model->used = mark;
            break;
        }
    }
    if (answered->offset < count) vm_more(model, count - answered->offset - (index - answered->offset), "series", index);
}

static void defaults_list(vm_model *model) {
    if (model->input.answered->target != STAFF_TARGET_NONE) {
        chosen_series(model);
    } else {
        all_series(model);
    }
}

static void read_tool(vm_model *model) {
    uint16_t tool = model->input.answered->call.ticket.tool;
    if (tool == STAFF_TOOL_LIST_POSITIONS) {
        positions(model);
    } else if (tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS) {
        defaults_list(model);
    } else {
        vm_lists(model);
    }
}

void vm_render(vm_model *model, const vm_input *input) {
    const staff_answered_shifts *answered = input->answered;
    model->input = *input;
    model->used = 0;
    model->is_error = false;
    if (answered->text_bytes != input->tail_bytes || answered->call.ticket.tool > STAFF_TOOL_SET_POSITION ||
        answered->outcome > STAFF_OUTCOME_BAD_ARGUMENTS) {
        broken(model);
    } else if (answered->outcome == STAFF_OUTCOME_BAD_ARGUMENTS && input->tail_bytes > 0u) {
        model->is_error = true;
        masked_tail(model);
    } else if (!allowed(answered->call.ticket.tool, answered->outcome) || !arguments_hold(model)) {
        broken(model);
    } else if (answered->outcome == STAFF_OUTCOME_READ) {
        read_tool(model);
    } else {
        vm_writes(model);
    }
}
