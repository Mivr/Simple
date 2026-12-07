#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_model.h"

enum { NOON = 720, MINUTE = 60, DAY_MINUTES = 1440, NAME_TEXT = 96, NOTES_FULL = 512 };

typedef struct model_shift {
    shifts_event event;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    bool start_given;
    bool end_given;
    bool pay_given;
    bool note_given;
    int64_t start_minute;
    int64_t end_minute;
    int32_t pay;
    const char *note;
    int16_t current_start;
    int16_t current_end;
} model_shift;

static shifts_shift seen[SHIFTS_PER_EVENT];

static void extras(model_run *run, model_shift *shift) {
    const model_pick *start = model_pick_of(run, MEMBER_START);
    const model_pick *end = model_pick_of(run, MEMBER_END);
    const model_pick *pay = model_pick_of(run, MEMBER_PAY);
    const model_pick *note = model_pick_of(run, MEMBER_NOTE);
    if (!model_format(run, MEMBER_START) || !model_format(run, MEMBER_END)) return;
    if (!model_format(run, MEMBER_PAY) || !model_format(run, MEMBER_NOTE)) return;
    shift->start_given = start != NULL;
    shift->start_minute = start == NULL ? 0 : start->number;
    shift->end_given = end != NULL;
    shift->end_minute = end == NULL ? 0 : end->number;
    shift->pay_given = pay != NULL;
    shift->pay = pay == NULL ? 0 : (int32_t)pay->number;
    shift->note_given = note != NULL;
    shift->note = note == NULL ? "" : note->ident;
}

static size_t look(model_run *run, const model_shift *shift) {
    size_t count = shifts_view(run->reader.roster, &shift->event, seen, SHIFTS_PER_EVENT);
    return count < SHIFTS_PER_EVENT ? count : SHIFTS_PER_EVENT;
}

static const shifts_shift *holding(size_t count, uint32_t person) {
    for (size_t index = 0; index < count; index++) {
        if (seen[index].person == person) return &seen[index];
    }
    return NULL;
}

static uint8_t open_slot(size_t count, uint8_t position, bool highest) {
    uint8_t found = 0;
    for (size_t index = 0; index < count; index++) {
        if (seen[index].position != position || seen[index].person != 0u) continue;
        if (found == 0u || highest) found = seen[index].slot;
    }
    return found;
}

static void no_open(model_run *run, uint8_t position) {
    char name[NAME_TEXT];
    model_position_name(run, name, sizeof name, position);
    model_fail_join(run, "no open ", name, " shift on this event; give slot, or use add_shift");
}

static void twice(model_run *run, const shifts_shift *held, uint32_t person) {
    char text[2 * NAME_TEXT + 64];
    size_t used = 0;
    (void)snprintf(text, sizeof text, "Refused: ");
    used = strlen(text);
    model_who(run, text + used, NAME_TEXT, person);
    used = strlen(text);
    (void)snprintf(text + used, sizeof text - used, " is already on ");
    used = strlen(text);
    model_position_name(run, text + used, NAME_TEXT, held->position);
    used = strlen(text);
    (void)snprintf(text + used, sizeof text - used, " %u of this event.", (unsigned)held->slot);
    model_fail(run, text);
}

static void default_slot(model_run *run, model_shift *shift, size_t count) {
    const shifts_shift *held = holding(count, shift->person);
    if (held != NULL && held->position == shift->position) {
        shift->slot = held->slot;
        return;
    }
    shift->slot = open_slot(count, shift->position, false);
    if (shift->slot != 0u) return;
    if (held != NULL) {
        twice(run, held, shift->person);
    } else {
        no_open(run, shift->position);
    }
}

static bool within(int64_t later, int64_t earlier, int16_t *minutes) {
    static const double bound = 86520.0;
    double gap = (double)later - (double)earlier;
    int64_t exact = 0;
    if (gap > bound || gap < -bound) return false;
    exact = (later - earlier) / MINUTE;
    if (exact > DAY_MINUTES || exact < -DAY_MINUTES) return false;
    *minutes = (int16_t)exact;
    return true;
}

static int64_t on_night(const shifts_event *event, int64_t minute) {
    int32_t night = eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    return eutime_local_to_utc(minute >= NOON ? night : night + 1, (int32_t)(minute * MINUTE),
                               VENUE_CALENDAR_UTC_OFFSET_S);
}

static void times(model_run *run, const model_shift *shift, staff_put_shift *put) {
    if (!shift->start_given && !shift->end_given) return;
    put->fix |= STAFF_FIX_TIMES;
    put->start_offset = shift->current_start;
    put->end_offset = shift->current_end;
    if (shift->event.state == SHIFTS_STATE_ORPHAN) return;
    if (shift->start_given &&
        !within(on_night(&shift->event, shift->start_minute), shift->event.start_utc, &put->start_offset)) {
        model_fail(run, "start_time must lie within a day of the event");
    }
    if (shift->end_given && !within(on_night(&shift->event, shift->end_minute), shift->event.end_utc, &put->end_offset)) {
        model_fail(run, "end_time must lie within a day of the event");
    }
}

static void note_room(model_run *run, const model_shift *shift) {
    const shifts_roster *roster = run->reader.roster;
    if (!shift->note_given || shift->note[0] == 0 || roster->n_notes < NOTES_FULL) return;
    if (shift->slot != 0u && shifts_note_of(roster, shift->event.identity, shift->position, shift->slot).len != 0u) {
        return;
    }
    model_fail(run, "Refused: the note store is full (512 notes); clear notes with an empty note.");
}

static void send(model_run *run, uint16_t kind, const model_shift *shift) {
    staff_put_shift put;
    memset(&put, 0, sizeof put);
    put.call = *run->prefix;
    memcpy(put.event, shift->event.identity, STAFF_ID_BYTES);
    put.person = shift->person;
    put.position = shift->position;
    put.slot = shift->slot;
    if (shift->pay_given) put.fix = STAFF_FIX_PAY;
    if (shift->pay_given) put.pay_cents = shift->pay;
    times(run, shift, &put);
    note_room(run, shift);
    if (run->failed) return;
    put.note_given = shift->note_given ? 1u : 0u;
    put.note_bytes = (uint16_t)strlen(shift->note);
    run->want->kind = kind;
    run->want->bytes = (uint32_t)(sizeof put + put.note_bytes);
    memcpy(run->want->payload, &put, sizeof put);
    memcpy(run->want->payload + sizeof put, shift->note, put.note_bytes);
}

static void send_key(model_run *run, uint16_t kind, const model_shift *shift) {
    staff_shift_key key;
    memset(&key, 0, sizeof key);
    key.call = *run->prefix;
    memcpy(key.event, shift->event.identity, STAFF_ID_BYTES);
    key.position = shift->position;
    key.slot = shift->slot;
    run->want->kind = kind;
    run->want->bytes = sizeof key;
    memcpy(run->want->payload, &key, sizeof key);
}

static bool slot_of(model_run *run, uint8_t *slot) {
    const model_pick *pick = model_pick_of(run, MEMBER_SLOT);
    if (!model_format(run, MEMBER_SLOT)) return false;
    *slot = pick == NULL ? 0u : (uint8_t)pick->number;
    return true;
}

static void current_of(model_shift *shift, size_t count) {
    const shifts_shift *current = NULL;
    for (size_t index = 0; index < count && current == NULL; index++) {
        if (seen[index].position == shift->position && seen[index].slot == shift->slot) current = &seen[index];
    }
    shift->current_start = current == NULL ? 0 : current->start_offset;
    shift->current_end = current == NULL ? 0 : current->end_offset;
}

static void assign(model_run *run, model_shift *shift) {
    size_t count = 0;
    model_event(run, &shift->event);
    model_position(run, true, &shift->position);
    if (!run->failed) slot_of(run, &shift->slot);
    ask_shifts_model_person(run, true, &shift->person);
    if (!run->failed) extras(run, shift);
    if (run->failed) return;
    count = look(run, shift);
    if (shift->slot == 0u) default_slot(run, shift, count);
    current_of(shift, count);
    if (!run->failed) send(run, STAFF_SHIFTS_ASSIGN, shift);
}

static void person_key(model_run *run, model_shift *shift) {
    char who[NAME_TEXT];
    const shifts_shift *held = holding(look(run, shift), shift->person);
    model_who(run, who, sizeof who, shift->person);
    if (held == NULL) model_fail_join(run, who, " has no shift on this event", "");
    shift->position = held == NULL ? 0u : held->position;
    shift->slot = held == NULL ? 0u : held->slot;
}

static void unassign_key(model_run *run, model_shift *shift, bool by_key) {
    if (shift->person != 0u && !by_key) {
        person_key(run, shift);
    } else if (shift->person != 0u || shift->position == 0u) {
        model_fail(run, "give person, or position and slot");
    } else if (shift->slot == 0u) {
        model_fail(run, "give slot with position");
    }
}

static void unassign(model_run *run, model_shift *shift) {
    bool by_key = model_given(run, MEMBER_POSITION) || model_given(run, MEMBER_SLOT);
    model_event(run, &shift->event);
    ask_shifts_model_person(run, false, &shift->person);
    model_position(run, false, &shift->position);
    if (!run->failed) slot_of(run, &shift->slot);
    if (run->failed) return;
    unassign_key(run, shift, by_key);
    if (!run->failed) send_key(run, STAFF_SHIFTS_UNASSIGN, shift);
}

static void add(model_run *run, model_shift *shift) {
    const shifts_series *defaults = NULL;
    model_event(run, &shift->event);
    model_position(run, true, &shift->position);
    ask_shifts_model_person(run, false, &shift->person);
    if (!run->failed) extras(run, shift);
    if (run->failed) return;
    defaults = shifts_defaults_of(run->reader.roster, shift->event.series);
    if (shift->event.state == SHIFTS_STATE_PLANNED && defaults != NULL && shift->event.start_utc >= defaults->since_utc) {
        for (size_t index = defaults->n_lines < SHIFTS_LINES_CAP ? defaults->n_lines : SHIFTS_LINES_CAP; index > 0; index--) {
            if (defaults->line[index - 1u].position != shift->position) continue;
            shift->current_start = defaults->line[index - 1u].start_offset;
            shift->current_end = defaults->line[index - 1u].end_offset;
        }
    }
    send(run, STAFF_SHIFTS_ADD, shift);
}

static void removal(model_run *run, model_shift *shift) {
    model_event(run, &shift->event);
    model_position(run, true, &shift->position);
    if (!run->failed) slot_of(run, &shift->slot);
    if (run->failed) return;
    if (shift->slot == 0u) shift->slot = open_slot(look(run, shift), shift->position, true);
    if (shift->slot == 0u) no_open(run, shift->position);
    if (!run->failed) send_key(run, STAFF_SHIFTS_REMOVE, shift);
}

void model_shift_tool(model_run *run) {
    static model_shift shift;
    memset(&shift, 0, sizeof shift);
    if (run->call->tool == STAFF_TOOL_ASSIGN_SHIFT) assign(run, &shift);
    if (run->call->tool == STAFF_TOOL_UNASSIGN_SHIFT) unassign(run, &shift);
    if (run->call->tool == STAFF_TOOL_ADD_SHIFT) add(run, &shift);
    if (run->call->tool == STAFF_TOOL_REMOVE_SHIFT) removal(run, &shift);
    if (run->failed) model_refuse(run);
}
