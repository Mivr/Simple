#include <stdio.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_model.h"

enum { UUID_TEXT = 36, HEX = 16, PEOPLE_KNOWN = 5, RANGE_LAST = 31 };

static const char *const people_names[PEOPLE_KNOWN] = {"Alex Example", "Sam Sample", "Kim Sample", "Jo Placeholder",
                                                       "Robin Gone"};

static const char forbidden[] =
    "use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person";

bool model_given(const model_run *run, model_member member) {
    return run->call->chosen[member] != NULL;
}

const model_pick *model_pick_of(const model_run *run, model_member member) {
    return run->call->chosen[member];
}

void model_fail(model_run *run, const char *text) {
    model_fail_join(run, text, "", "");
}

void model_fail_join(model_run *run, const char *before, const char *middle, const char *after) {
    int written = 0;
    if (run->failed) return;
    run->failed = true;
    written = snprintf(run->text, sizeof run->text, "%s%s%s", before, middle, after);
    run->text_bytes = written < 0 ? 0u : (size_t)written;
}

bool model_format(model_run *run, model_member member) {
    const model_pick *pick = model_pick_of(run, member);
    if (!run->failed && pick != NULL && pick->text != NULL) model_fail(run, pick->text);
    return !run->failed;
}

static int hex_of(char letter) {
    if (letter >= '0' && letter <= '9') return letter - '0';
    if (letter >= 'a' && letter <= 'f') return letter - 'a' + 10;
    return -1;
}

bool ask_shifts_model_uuid(const char *text, uint8_t identity[STAFF_ID_BYTES]) {
    size_t place = 0;
    if (text == NULL || strlen(text) != UUID_TEXT) return false;
    for (size_t index = 0; index < STAFF_ID_BYTES; index++) {
        if (text[place] == '-') place++;
        if (hex_of(text[place]) < 0 || hex_of(text[place + 1u]) < 0) return false;
        identity[index] = (uint8_t)(hex_of(text[place]) * HEX + hex_of(text[place + 1u]));
        place += 2u;
    }
    return true;
}

void ask_shifts_model_answer(model_run *run, const staff_answered_shifts *answered) {
    staff_answered_shifts fixed = *answered;
    fixed.call = *run->prefix;
    fixed.text_bytes = (uint16_t)run->text_bytes;
    run->want->kind = STAFF_ANSWERED_SHIFTS;
    run->want->bytes = (uint32_t)(sizeof fixed + run->text_bytes);
    memcpy(run->want->payload, &fixed, sizeof fixed);
    memcpy(run->want->payload + sizeof fixed, run->text, run->text_bytes);
}

void model_refuse(model_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = STAFF_OUTCOME_BAD_ARGUMENTS;
    ask_shifts_model_answer(run, &answered);
}

static bool event_of(model_run *run, const char *ident, shifts_event *event, const char *missing) {
    uint8_t identity[STAFF_ID_BYTES];
    if (ask_shifts_model_uuid(ident, identity) && shifts_event_of(&run->reader, identity, event)) return true;
    model_fail(run, missing);
    return false;
}

static bool event_by_date(model_run *run, shifts_event *event) {
    const model_pick *by_date = model_pick_of(run, MEMBER_DATE);
    if (by_date == NULL || !model_format(run, MEMBER_DATE)) return false;
    if (by_date->lookup != NULL) model_fail(run, by_date->lookup);
    return !run->failed && event_of(run, by_date->ident, event, "the date names no event");
}

bool model_event(model_run *run, shifts_event *event) {
    const model_pick *by_id = model_pick_of(run, MEMBER_EVENT);
    bool by_date = model_given(run, MEMBER_DATE);
    if (run->failed) return false;
    if (by_id != NULL && by_date) model_fail(run, "give event_id or date, not both");
    if (by_id == NULL && !by_date) model_fail(run, "give event_id or date");
    if (by_id != NULL && model_format(run, MEMBER_EVENT)) {
        return event_of(run, by_id->ident, event, "event_id: no such event in the calendar or in the shifts");
    }
    return event_by_date(run, event);
}

bool model_position(model_run *run, bool required, uint8_t *position) {
    const model_pick *pick = model_pick_of(run, MEMBER_POSITION);
    if (run->failed) return false;
    if (pick == NULL) {
        if (required) model_fail(run, "position must be a position name; list_positions shows them");
        return !run->failed;
    }
    if (!model_format(run, MEMBER_POSITION)) return false;
    *position = shifts_position_by_name(run->reader.roster, core_str_from_cstr(pick->ident));
    if (*position == 0u) model_fail_join(run, "unknown position ", pick->ident, "; list_positions shows them");
    return !run->failed;
}

bool ask_shifts_model_person(model_run *run, bool required, uint32_t *person) {
    const model_pick *pick = model_pick_of(run, MEMBER_PERSON);
    if (run->failed) return false;
    if (pick == NULL) {
        if (required) model_fail(run, "person must be a person id or an email");
        return !run->failed;
    }
    if (!model_format(run, MEMBER_PERSON)) return false;
    if (pick->lookup != NULL) model_fail(run, pick->lookup);
    *person = (uint32_t)pick->number;
    return !run->failed;
}

bool model_offset(model_run *run, uint32_t *offset) {
    const model_pick *pick = model_pick_of(run, MEMBER_OFFSET);
    if (!model_format(run, MEMBER_OFFSET)) return false;
    *offset = pick == NULL ? 0u : (uint32_t)pick->number;
    return true;
}

void model_who(model_run *run, char *out, size_t capacity, uint32_t person) {
    (void)run;
    if (person == 0u) {
        (void)snprintf(out, capacity, "OPEN");
    } else if (person <= PEOPLE_KNOWN) {
        (void)snprintf(out, capacity, "%s (#%u)", people_names[person - 1u], (unsigned)person);
    } else {
        (void)snprintf(out, capacity, "#%u", (unsigned)person);
    }
}

void model_position_name(model_run *run, char *out, size_t capacity, uint8_t position) {
    const shifts_position *held = shifts_position_of(run->reader.roster, position);
    const char *end = NULL;
    if (held == NULL) {
        (void)snprintf(out, capacity, "position %u", (unsigned)position);
        return;
    }
    end = memchr(held->name, 0, sizeof held->name);
    (void)snprintf(out, capacity, "%.*s", (int)(end == NULL ? sizeof held->name : (size_t)(end - held->name)), held->name);
}

static bool list_forbidden(const model_run *run, const staff_answered_shifts *answered) {
    bool by_date = model_given(run, MEMBER_DATE);
    bool by_range = model_given(run, MEMBER_FROM);
    if (by_date && by_range) return true;
    return model_given(run, MEMBER_EVENT) && (by_date || by_range || answered->person != 0u);
}

static uint8_t list_target(const model_run *run) {
    if (model_given(run, MEMBER_DATE)) return STAFF_TARGET_NIGHT;
    return model_given(run, MEMBER_FROM) ? STAFF_TARGET_RANGE : STAFF_TARGET_NONE;
}

static void list_combination(model_run *run, staff_answered_shifts *answered) {
    const model_pick *date = model_pick_of(run, MEMBER_DATE);
    if (model_given(run, MEMBER_FROM) != model_given(run, MEMBER_TO)) {
        model_fail(run, "from_date and to_date must be given together");
    }
    if (list_forbidden(run, answered)) model_fail(run, forbidden);
    if (date != NULL) answered->from_night = answered->to_night = (int32_t)date->number;
    if (answered->to_night < answered->from_night) model_fail(run, "to_date must not be before from_date");
    if (answered->to_night - answered->from_night >= RANGE_LAST) model_fail(run, "a range holds at most 31 nights");
    answered->target = list_target(run);
}

static void list_event(model_run *run, staff_answered_shifts *answered) {
    shifts_event event;
    const model_pick *pick = model_pick_of(run, MEMBER_EVENT);
    if (run->failed || pick == NULL || !model_format(run, MEMBER_EVENT)) return;
    if (!event_of(run, pick->ident, &event, "event_id: no such event in the calendar or in the shifts")) return;
    answered->target = STAFF_TARGET_EVENT;
    memcpy(answered->event, event.identity, STAFF_ID_BYTES);
}

static int32_t night_of(model_run *run, model_member member) {
    const model_pick *pick = model_pick_of(run, member);
    if (!model_format(run, member) || pick == NULL) return 0;
    return (int32_t)pick->number;
}

static void list_shifts(model_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    model_format(run, MEMBER_DATE);
    answered.from_night = night_of(run, MEMBER_FROM);
    answered.to_night = night_of(run, MEMBER_TO);
    ask_shifts_model_person(run, false, &answered.person);
    model_offset(run, &answered.offset);
    if (!run->failed) list_combination(run, &answered);
    list_event(run, &answered);
    if (run->failed) {
        model_refuse(run);
        return;
    }
    answered.outcome = STAFF_OUTCOME_READ;
    ask_shifts_model_answer(run, &answered);
}

static void my_shifts(model_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    model_offset(run, &answered.offset);
    answered.person = run->prefix->ticket.person;
    if (answered.person == 0u) model_fail(run, "you are not signed in as a person");
    if (run->failed) {
        model_refuse(run);
        return;
    }
    answered.outcome = STAFF_OUTCOME_READ;
    ask_shifts_model_answer(run, &answered);
}

static void unknown_key(model_run *run) {
    const char *after = model_tool_after(run->call->tool);
    if (after == NULL) {
        model_fail(run, "unknown argument zz; the tool takes no arguments");
    } else {
        model_fail_join(run, "unknown argument zz; the arguments are ", after, "");
    }
    model_refuse(run);
}

static void read_positions(model_run *run) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = STAFF_OUTCOME_READ;
    ask_shifts_model_answer(run, &answered);
}

void model_expect_of(const model_call *call, const shifts_reader *reader, const call_request *prefix,
                     model_expect *want) {
    static model_run run;
    memset(&run, 0, sizeof run);
    run.call = call;
    run.reader = *reader;
    run.prefix = prefix;
    run.want = want;
    if (call->unknown) {
        unknown_key(&run);
    } else if (call->tool == STAFF_TOOL_LIST_SHIFTS) {
        list_shifts(&run);
    } else if (call->tool == STAFF_TOOL_MY_SHIFTS) {
        my_shifts(&run);
    } else if (call->tool >= STAFF_TOOL_ASSIGN_SHIFT && call->tool <= STAFF_TOOL_REMOVE_SHIFT) {
        model_shift_tool(&run);
    } else if (call->tool == STAFF_TOOL_LIST_POSITIONS) {
        read_positions(&run);
    } else if (call->tool == STAFF_TOOL_SET_POSITION) {
        model_set_position(&run);
    } else {
        model_defaults_tool(&run);
    }
}
