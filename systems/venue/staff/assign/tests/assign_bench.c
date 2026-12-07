#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/tests/assign_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, SENT_BYTES = 512, EVENT_MARK = 0xE7, SERIES_MARK = 0x5E };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static shifts_state shifts_instance_state;
static venue_calendar_state calendar_state;
static venue_calendar_state calendar_image;
static venue_people_state people_state;
static venue_people_state people_image;
static evtest_kit kit;
static bool refusing;

static void refuser_on_row_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, STAFF_SHIFTS_PUT_POSITION, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .handle = refuser_on_row_set},
};

static const ev_module refuser_module = {.name = "staff.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &shifts_instance_state, .state_bytes = sizeof shifts_instance_state},
    {.module = &assign_module},
    {.module = &refuser_module},
};

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_module = {.name = "venue.calendar", .selectors = calendar_selectors,
                                          .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module people_module = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
    {.module = &people_module, .state = &people_state, .state_bytes = sizeof people_state},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {STAFF_SHIFTS_ASSIGN, &staff_shifts_assign_entry},
    {STAFF_SHIFTS_UNASSIGN, &staff_shifts_unassign_entry},
    {STAFF_SHIFTS_ADD, &staff_shifts_add_entry},
    {STAFF_SHIFTS_REMOVE, &staff_shifts_remove_entry},
    {STAFF_CLOCK_TICK, &clock_tick_entry},
};

bool assign_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.assign", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool assign_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = assign_bench_open();
        return opened;
    }
    refusing = false;
    kit.journal_used = 0;
    memset(&calendar_image, 0, sizeof calendar_image);
    memset(&people_image, 0, sizeof people_image);
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *assign_bench_kit(void) {
    return &kit;
}

const shifts_roster *assign_bench_roster(void) {
    return &shifts_instance_state.roster;
}

shifts_roster *assign_bench_roster_to_change(void) {
    return &shifts_instance_state.roster;
}

shifts_reader bench_reader(void) {
    shifts_reader reader = {.roster = &shifts_instance_state.roster, .calendar = &calendar_state.calendar};
    return reader;
}

const venue_people_people *bench_people(void) {
    return &people_state.people;
}

void assign_bench_refusing(bool value) {
    refusing = value;
}

int64_t assign_bench_seconds(int64_t seconds) {
    return seconds * 1000000;
}

static void numbered(uint8_t identity[STAFF_ID_BYTES], uint8_t mark, unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = mark;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

void assign_bench_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number) {
    numbered(identity, EVENT_MARK, number);
}

void assign_bench_series_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number) {
    if (number == 0) {
        memset(identity, 0, STAFF_ID_BYTES);
        return;
    }
    numbered(identity, SERIES_MARK, number);
}

int64_t assign_bench_start(uint32_t night) {
    return BENCH_NOW + (int64_t)night * BENCH_DAY;
}

bool assign_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = assign_bench_seconds(BENCH_NOW),
                          .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool assign_bench_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    return assign_bench_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

bool assign_bench_defaults(uint32_t series, const shifts_line *lines, uint32_t count, int64_t since_s) {
    staff_defaults fact = {.line_count = (uint16_t)count};
    uint32_t tail_bytes = (uint32_t)(count * sizeof lines[0]);
    evtest_event event = {.kind = STAFF_SHIFTS_DEFAULTS_SET, .len = (uint32_t)sizeof fact + tail_bytes,
                          .payload = sent, .time_us = assign_bench_seconds(since_s), .stored = true};
    memset(sent, 0, sizeof sent);
    assign_bench_series_id(fact.series, series);
    memcpy(sent, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(sent + sizeof fact, lines, tail_bytes);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool assign_bench_row(uint32_t event, shifts_place place, uint8_t flags, uint32_t person) {
    staff_shift_row row = {.position = place.position, .slot = place.slot, .flags = flags, .person = person,
                           .pay_cents = STAFF_PAY_NONE};
    assign_bench_id(row.event, event);
    return assign_bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool assign_bench_note(uint32_t event, uint8_t position, uint8_t slot, const char *text) {
    staff_note note = {.position = position, .slot = slot, .note_bytes = (uint16_t)strlen(text)};
    assign_bench_id(note.event, event);
    memset(sent, 0, sizeof sent);
    memcpy(sent, &note, sizeof note);
    memcpy(sent + sizeof note, text, note.note_bytes);
    return assign_bench_fold(STAFF_SHIFTS_NOTE_SET, sent, (uint32_t)sizeof note + note.note_bytes);
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_calendar *image = &calendar_image.calendar;
    assign_bench_id(identity, number);
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used != 0 && memcmp(image->events[index].core.event_id, identity, sizeof identity) == 0) {
            return &image->events[index];
        }
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (image->events[index].used == 0) return &image->events[index];
    }
    return NULL;
}

static bool place_event(unsigned number, int64_t start, int64_t end, uint8_t brand) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL) return false;
    if (entry->used == 0) calendar_image.calendar.n_events++;
    entry->used = 1;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    entry->core.brand = brand;
    entry->core.status = 1;
    entry->core.kind = 1;
    assign_bench_id(entry->core.event_id, number);
    return true;
}

bool assign_bench_event(uint32_t number, int64_t start, int64_t end) {
    return place_event(number, start, end, 1);
}

bool bench_draft(unsigned number) {
    return place_event(number, 0, 0, 0);
}

bool assign_bench_series(uint32_t number) {
    venue_calendar_calendar *image = &calendar_image.calendar;
    for (unsigned index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (image->series[index].series_id[0] != 0) continue;
        assign_bench_series_id(image->series[index].series_id, number);
        memcpy(image->series[index].name, "Velvet Nights", 13);
        image->n_series++;
        return true;
    }
    return false;
}

bool assign_bench_link(uint32_t event, uint32_t series) {
    venue_calendar_entry *entry = calendar_slot(event);
    if (entry == NULL || entry->used == 0) return false;
    assign_bench_series_id(entry->series, series);
    return true;
}

bool assign_bench_drop_event(uint32_t number) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL || entry->used == 0) return false;
    memset(entry, 0, sizeof *entry);
    calendar_image.calendar.n_events--;
    return true;
}

bool assign_bench_commit_calendar(void) {
    return evtest_kit_preset(&kit, "venue.calendar", &calendar_image.calendar, sizeof calendar_image.calendar) ==
           EVTEST_OK;
}

void assign_bench_person(uint32_t number, bool active) {
    venue_people_people *image = &people_image.people;
    venue_people_person *person = &image->person[image->n_people++];
    person->number = number;
    person->active = active ? 1u : 0u;
    memcpy(person->name, "Invented Person", 15);
}

bool assign_bench_commit_people(void) {
    return evtest_kit_preset(&kit, "venue.people", &people_image.people, sizeof people_image.people) == EVTEST_OK;
}

static bool scene_positions(void) {
    return assign_bench_position(BENCH_BARMAN, "barman", 7000) && assign_bench_position(BENCH_HOST, "host", 6500) &&
           assign_bench_position(BENCH_DOOR, "door", 6000) && assign_bench_position(BENCH_DJ, "dj", STAFF_PAY_NONE);
}

static bool scene_calendar(void) {
    shifts_line lines[2] = {{BENCH_BARMAN, 2, -60, 60}, {BENCH_HOST, 1, -30, 0}};
    if (!assign_bench_series(3) || !assign_bench_defaults(3, lines, 2, BENCH_NOW)) return false;
    if (!assign_bench_event(1, assign_bench_start(1), assign_bench_start(1) + 7 * BENCH_HOUR) || !assign_bench_link(1, 3)) return false;
    return assign_bench_event(2, assign_bench_start(2), assign_bench_start(2) + 4 * BENCH_HOUR);
}

bool assign_bench_scene(void) {
    if (!assign_bench_reset() || !scene_positions() || !scene_calendar()) return false;
    assign_bench_person(BENCH_ALEX, true);
    assign_bench_person(BENCH_SAM, true);
    assign_bench_person(BENCH_KIM, true);
    assign_bench_person(BENCH_JO, false);
    return assign_bench_commit_calendar() && assign_bench_commit_people();
}

call_request assign_bench_call(uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

static evtest_rc send(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail);
    evtest_event event = {.kind = kind, .len = fixed_bytes + tail_bytes, .payload = sent,
                          .time_us = assign_bench_seconds(BENCH_NOW), .stored = true};
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (tail_bytes > 0) memcpy(sent + fixed_bytes, tail, tail_bytes);
    return evtest_kit_step(&kit, &event);
}

staff_put_shift assign_bench_shift(uint32_t event, const bench_put *put) {
    staff_put_shift request = {.call = assign_bench_call(STAFF_TOOL_ASSIGN_SHIFT), .person = put->person,
                               .position = put->position, .slot = put->slot, .fix = put->fix,
                               .start_offset = put->start_offset, .end_offset = put->end_offset,
                               .pay_cents = put->pay_cents};
    assign_bench_id(request.event, event);
    return request;
}

evtest_rc bench_send_shift(uint16_t kind, const staff_put_shift *request, const char *note) {
    staff_put_shift given = *request;
    if (note != NULL) {
        given.note_given = 1;
        given.note_bytes = (uint16_t)strlen(note);
    }
    return send(kind, &given, sizeof given, note);
}

staff_shift_key assign_bench_key(uint32_t event, uint8_t position, uint8_t slot) {
    staff_shift_key key = {.call = assign_bench_call(STAFF_TOOL_UNASSIGN_SHIFT), .position = position, .slot = slot};
    assign_bench_id(key.event, event);
    return key;
}

evtest_rc bench_send_key(uint16_t kind, const staff_shift_key *request) {
    return send(kind, request, sizeof *request, NULL);
}

evtest_rc bench_assign(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    staff_put_shift request = assign_bench_shift(event, &(bench_put){.position = position, .slot = slot, .person = person});
    return bench_send_shift(STAFF_SHIFTS_ASSIGN, &request, NULL);
}

evtest_rc assign_bench_add(uint32_t event, uint8_t position, uint32_t person) {
    staff_put_shift request = assign_bench_shift(event, &(bench_put){.position = position, .person = person});
    request.call.ticket.tool = STAFF_TOOL_ADD_SHIFT;
    return bench_send_shift(STAFF_SHIFTS_ADD, &request, NULL);
}

evtest_rc bench_unassign(unsigned event, uint8_t position, uint8_t slot) {
    staff_shift_key key = assign_bench_key(event, position, slot);
    return bench_send_key(STAFF_SHIFTS_UNASSIGN, &key);
}

evtest_rc assign_bench_remove(uint32_t event, uint8_t position, uint8_t slot) {
    staff_shift_key key = assign_bench_key(event, position, slot);
    key.call.ticket.tool = STAFF_TOOL_REMOVE_SHIFT;
    return bench_send_key(STAFF_SHIFTS_REMOVE, &key);
}

evtest_rc assign_bench_tick(int64_t seconds) {
    clock_tick tick = {.missed = 0};
    evtest_event event = {.kind = STAFF_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                          .time_us = assign_bench_seconds(seconds), .stored = true};
    return evtest_kit_step(&kit, &event);
}

uint32_t assign_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *payload_at(uint32_t index, uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) return NULL;
    return payload;
}

uint16_t assign_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

staff_answered_shifts assign_bench_answered(uint32_t index) {
    staff_answered_shifts answered;
    const unsigned char *payload = payload_at(index, STAFF_ANSWERED_SHIFTS);
    memset(&answered, 0, sizeof answered);
    if (payload != NULL) memcpy(&answered, payload, sizeof answered);
    return answered;
}

uint32_t bench_answer_outcome(uint32_t index) {
    return assign_bench_answered(index).outcome;
}

uint32_t bench_answer_person(uint32_t index) {
    return assign_bench_answered(index).person;
}

uint32_t bench_answer_slot(uint32_t index) {
    return assign_bench_answered(index).slot;
}

uint32_t bench_answer_position(uint32_t index) {
    return assign_bench_answered(index).position;
}

uint32_t bench_answer_reason(uint32_t index) {
    return assign_bench_answered(index).reason;
}

uint32_t bench_answer_note_outcome(uint32_t index) {
    return assign_bench_answered(index).note_outcome;
}

uint32_t bench_answer_note_reason(uint32_t index) {
    return assign_bench_answered(index).note_reason;
}

uint32_t bench_answer_tool(uint32_t index) {
    return assign_bench_answered(index).call.ticket.tool;
}

staff_shift_refusal assign_bench_refusal(uint32_t index) {
    staff_shift_refusal refusal;
    const unsigned char *payload = payload_at(index, STAFF_SHIFTS_REJECTED);
    memset(&refusal, 0, sizeof refusal);
    if (payload != NULL) memcpy(&refusal, payload, sizeof refusal);
    return refusal;
}

staff_shift_row bench_row_at(uint32_t index) {
    staff_shift_row row;
    const unsigned char *payload = payload_at(index, STAFF_SHIFTS_ROW_SET);
    memset(&row, 0, sizeof row);
    if (payload != NULL) memcpy(&row, payload, sizeof row);
    return row;
}

staff_note bench_note_at(uint32_t index) {
    staff_note note;
    const unsigned char *payload = payload_at(index, STAFF_SHIFTS_NOTE_SET);
    memset(&note, 0, sizeof note);
    if (payload != NULL) memcpy(&note, payload, sizeof note);
    return note;
}

uint8_t assign_bench_reason(void) {
    uint32_t last = assign_bench_count();
    if (last == 0) return 0;
    last--;
    return assign_bench_kind(last) == STAFF_ANSWERED_SHIFTS ? assign_bench_answered(last).reason : 0xFF;
}

uint8_t assign_bench_outcome(void) {
    uint32_t last = assign_bench_count();
    if (last == 0) return 0;
    return assign_bench_answered(last - 1u).outcome;
}

const shifts_entry *assign_bench_entry(uint32_t event) {
    uint8_t identity[STAFF_ID_BYTES];
    assign_bench_id(identity, event);
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &assign_bench_roster()->event[index];
        if (entry->state != SHIFTS_ENTRY_FREE && memcmp(entry->identity, identity, sizeof identity) == 0) return entry;
    }
    return NULL;
}

size_t assign_bench_view(uint32_t event, shifts_shift *shifts, size_t cap) {
    shifts_event found;
    uint8_t identity[STAFF_ID_BYTES];
    shifts_reader reader = bench_reader();
    assign_bench_id(identity, event);
    if (!shifts_event_of(&reader, identity, &found)) return 0;
    return shifts_view(assign_bench_roster(), &found, shifts, cap);
}

unsigned bench_code(const shifts_shift *shift) {
    return shift->position * 1000u + shift->slot * 10u + shift->source;
}

uint32_t bench_person_on(unsigned event, uint8_t position, uint8_t slot) {
    static shifts_shift shown[SHIFTS_PER_EVENT];
    size_t count = assign_bench_view(event, shown, SHIFTS_PER_EVENT);
    for (size_t index = 0; index < count; index++) {
        if (shown[index].position == position && shown[index].slot == slot) return shown[index].person;
    }
    return 0;
}

core_str_t bench_note_text(unsigned event, uint8_t position, uint8_t slot) {
    uint8_t identity[STAFF_ID_BYTES];
    assign_bench_id(identity, event);
    return shifts_note_of(assign_bench_roster(), identity, position, slot);
}
