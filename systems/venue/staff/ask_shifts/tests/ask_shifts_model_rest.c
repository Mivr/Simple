#include <stdio.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_model.h"

enum { LINE_TEXT = 160, HEADS_MAX = 12, COUNT_MAX = 12, OFFSET_MAX = 1440 };

typedef struct model_selection {
    bool chosen;
    uint8_t series[STAFF_ID_BYTES];
    uint8_t event[STAFF_ID_BYTES];
} model_selection;

static size_t selectors_given(const model_run *run) {
    size_t given = 0;
    given += model_given(run, MEMBER_SERIES) ? 1u : 0u;
    given += model_given(run, MEMBER_EVENT) ? 1u : 0u;
    given += model_given(run, MEMBER_DATE) ? 1u : 0u;
    return given;
}

static void series_of_event(model_run *run, model_selection *selection) {
    static const uint8_t zero[STAFF_ID_BYTES] = {0};
    shifts_event event;
    memset(&event, 0, sizeof event);
    if (!model_event(run, &event)) return;
    if (memcmp(event.series, zero, sizeof zero) == 0) model_fail(run, "the event has no series");
    memcpy(selection->series, event.series, STAFF_ID_BYTES);
    memcpy(selection->event, event.identity, STAFF_ID_BYTES);
}

static void select_series(model_run *run, model_selection *selection) {
    size_t given = selectors_given(run);
    selection->chosen = given != 0u;
    if (given > 1u) model_fail(run, "give only one of series_id, event_id and date");
    if (given != 1u || run->failed) return;
    if (!model_given(run, MEMBER_SERIES)) {
        series_of_event(run, selection);
    } else if (model_format(run, MEMBER_SERIES)) {
        (void)ask_shifts_model_uuid(model_pick_of(run, MEMBER_SERIES)->ident, selection->series);
    }
}

static void list_defaults(model_run *run) {
    staff_answered_shifts answered;
    model_selection selection;
    memset(&answered, 0, sizeof answered);
    memset(&selection, 0, sizeof selection);
    select_series(run, &selection);
    model_offset(run, &answered.offset);
    if (run->failed) {
        model_refuse(run);
        return;
    }
    answered.outcome = STAFF_OUTCOME_READ;
    answered.target = selection.chosen ? STAFF_TARGET_EVENT : STAFF_TARGET_NONE;
    memcpy(answered.series, selection.series, STAFF_ID_BYTES);
    memcpy(answered.event, selection.event, STAFF_ID_BYTES);
    ask_shifts_model_answer(run, &answered);
}

static bool line_fail(model_run *run, size_t index, const char *rest) {
    char text[LINE_TEXT];
    (void)snprintf(text, sizeof text, "shifts[%zu]%s", index, rest);
    model_fail(run, text);
    return false;
}

static bool outside(bool given, int64_t value, int64_t low, int64_t high) {
    return given && (value < low || value > high);
}

static bool line_number(model_run *run, size_t index, const model_line *line, staff_request_line *out) {
    if (outside(line->counted, line->count, 1, COUNT_MAX)) {
        return line_fail(run, index, ".count must be an integer from 1 to 12");
    }
    if (outside(line->started, line->start, -OFFSET_MAX, OFFSET_MAX)) {
        return line_fail(run, index, ".start_offset_min must be minutes from -1440 to 1440");
    }
    if (outside(line->ended, line->end, -OFFSET_MAX, OFFSET_MAX)) {
        return line_fail(run, index, ".end_offset_min must be minutes from -1440 to 1440");
    }
    out->count = (uint8_t)(line->counted ? line->count : 1);
    out->start_offset = (int16_t)(line->started ? line->start : 0);
    out->end_offset = (int16_t)(line->ended ? line->end : 0);
    return true;
}

static bool unknown_position(model_run *run, size_t index, const char *name) {
    char text[LINE_TEXT];
    (void)snprintf(text, sizeof text, "shifts[%zu].position: unknown position %s", index, name);
    model_fail(run, text);
    return false;
}

static bool line_of(model_run *run, size_t index, const model_line *line, staff_request_line *out) {
    if (line->name == NULL || line->extra_key) {
        return line_fail(run, index, " must be an object with position, count, start_offset_min and end_offset_min");
    }
    out->position = shifts_position_by_name(run->reader.roster, core_str_from_cstr(line->name));
    if (out->position == 0u) return unknown_position(run, index, line->name);
    return line_number(run, index, line, out);
}

static uint8_t lines_of(model_run *run, staff_request_line *lines) {
    const model_pick *pick = model_pick_of(run, MEMBER_SHIFTS);
    size_t heads = 0;
    if (run->failed) return 0;
    if (pick == NULL) model_fail(run, "shifts must be a list of at most 12 lines");
    if (!model_format(run, MEMBER_SHIFTS) || pick->lines == NULL) return 0;
    for (uint8_t index = 0; index < pick->line_count; index++) {
        if (!line_of(run, index, &pick->lines[index], &lines[index])) return 0;
        heads += lines[index].count;
    }
    if (heads > HEADS_MAX) model_fail(run, "shifts: at most 12 shifts in all");
    return pick->line_count;
}

static void set_defaults(model_run *run) {
    model_selection selection;
    staff_request_line lines[MODEL_LINES_MAX];
    staff_put_defaults put;
    uint8_t count = 0;
    memset(&selection, 0, sizeof selection);
    memset(lines, 0, sizeof lines);
    select_series(run, &selection);
    if (!selection.chosen) model_fail(run, "give series_id, event_id or date");
    count = lines_of(run, lines);
    if (run->failed) {
        model_refuse(run);
        return;
    }
    memset(&put, 0, sizeof put);
    put.call = *run->prefix;
    memcpy(put.series, selection.series, STAFF_ID_BYTES);
    put.line_count = count;
    run->want->kind = STAFF_SHIFTS_PUT_DEFAULTS;
    run->want->bytes = (uint32_t)(sizeof put + count * sizeof lines[0]);
    memcpy(run->want->payload, &put, sizeof put);
    memcpy(run->want->payload + sizeof put, lines, count * sizeof lines[0]);
}

void model_defaults_tool(model_run *run) {
    if (run->call->tool == STAFF_TOOL_LIST_DEFAULT_SHIFTS) list_defaults(run);
    if (run->call->tool == STAFF_TOOL_SET_DEFAULT_SHIFTS) set_defaults(run);
}

typedef struct model_position_args {
    uint8_t number;
    bool number_given;
    bool pay_given;
    int32_t pay;
    const char *name;
} model_position_args;

static void position_reads(model_run *run, model_position_args *args) {
    const model_pick *number = model_pick_of(run, MEMBER_ID);
    const model_pick *name = model_pick_of(run, MEMBER_NAME);
    const model_pick *pay = model_pick_of(run, MEMBER_PAY);
    args->number_given = number != NULL;
    args->pay_given = pay != NULL;
    args->pay = SHIFTS_NO_PAY;
    args->name = "";
    if (model_format(run, MEMBER_ID) && number != NULL) args->number = (uint8_t)number->number;
    if (!run->failed && number != NULL && shifts_position_of(run->reader.roster, args->number) == NULL) {
        model_fail(run, "id: no position with that id");
    }
    if (model_format(run, MEMBER_NAME) && name != NULL) args->name = name->ident;
    if (model_format(run, MEMBER_PAY) && pay != NULL) args->pay = (int32_t)pay->number;
}

static void position_args(model_run *run, model_position_args *args) {
    bool named = false;
    position_reads(run, args);
    if (run->failed) return;
    named = args->name[0] != 0;
    if (args->number == 0u && !named) model_fail(run, "give name, or id");
    if (args->number != 0u && !named && !args->pay_given) model_fail(run, "give name or pay_cents to change");
}

static void unchanged(model_run *run, uint8_t position) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = STAFF_OUTCOME_UNCHANGED;
    answered.position = position;
    ask_shifts_model_answer(run, &answered);
}

static void position_record(const model_run *run, const model_position_args *args, staff_put_position *put) {
    const shifts_position *held = shifts_position_of(run->reader.roster, put->position);
    put->pay_cents = held != NULL ? held->pay_cents : args->pay;
    if (held != NULL) memcpy(put->name, held->name, sizeof put->name);
    if (held == NULL || (args->number_given && args->name[0] != 0)) {
        memset(put->name, 0, sizeof put->name);
        memcpy(put->name, args->name, strlen(args->name));
    }
    if (args->pay_given) put->pay_cents = args->pay;
}

void model_set_position(model_run *run) {
    model_position_args args;
    staff_put_position put;
    memset(&args, 0, sizeof args);
    position_args(run, &args);
    if (run->failed) {
        model_refuse(run);
        return;
    }
    memset(&put, 0, sizeof put);
    put.call = *run->prefix;
    put.position = args.number;
    if (put.position == 0u) put.position = shifts_position_by_name(run->reader.roster, core_str_from_cstr(args.name));
    if (put.position != 0u && !args.pay_given && !args.number_given) {
        unchanged(run, put.position);
        return;
    }
    position_record(run, &args, &put);
    run->want->kind = STAFF_SHIFTS_PUT_POSITION;
    run->want->bytes = sizeof put;
    memcpy(run->want->payload, &put, sizeof put);
}
