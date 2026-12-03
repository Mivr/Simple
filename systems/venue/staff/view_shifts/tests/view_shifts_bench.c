#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum {
    AREA_BYTES = 1048576,
    JOURNAL_BYTES = 16777216,
    SENT_BYTES = STAFF_ANSWERED_SHIFTS_BYTES + VB_TEXT_MAX + 16,
    SYSTEM_NUMBER = 1,
    STAFF_SLOT = 4
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(view_shifts_scratch)];
static char rendered[ROWS_TEXT_MAX + 1];
static shifts_state roster_state;
static venue_calendar_state calendar_shared;
static venue_people_state people_shared;
static shifts_roster staged_roster;
static venue_calendar_calendar staged_calendar;
static venue_people_people staged_people;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_calendar_state)};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_shared, .state_bytes = sizeof calendar_shared},
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &roster_state, .state_bytes = sizeof roster_state},
    {.module = &view_shifts_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 2};

bool vb_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.view_shifts", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(&staged_roster, 0, sizeof staged_roster);
    memset(&staged_calendar, 0, sizeof staged_calendar);
    memset(&staged_people, 0, sizeof staged_people);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

const evtest *vb_get(void) {
    return &kit.bench;
}

shifts_roster *vb_roster(void) {
    return &staged_roster;
}

bool vb_publish(void) {
    if (evtest_kit_preset(&kit, "staff.roster", &staged_roster, sizeof staged_roster) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "venue.calendar", &staged_calendar, sizeof staged_calendar) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "venue.people", &staged_people, sizeof staged_people) == EVTEST_OK;
}

int64_t vb_local(const char *date, int32_t hour, int32_t minute) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return eutime_local_to_utc(day, hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

int32_t vb_day(const char *date) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(date), &day) ? day : 0;
}

static int nibble(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    return digit - 'a' + 10;
}

void vb_id(uint8_t identity[16], const char *text) {
    size_t at = 0;
    for (size_t index = 0; index < 16; index++) {
        while (text[at] == '-') at++;
        identity[index] = (uint8_t)(nibble(text[at]) * 16 + nibble(text[at + 1u]));
        at += 2;
    }
}

void vb_person(uint32_t number, const char *name, const char *email, bool active) {
    venue_people_person *record = &staged_people.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = active ? 1u : 0u;
    memcpy(record->name, name, strlen(name));
    memcpy(record->email, email, strlen(email));
    if (staged_people.n_people < number) staged_people.n_people = number;
}

static void fold_roster(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &shifts_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&staged_roster, &head, payload);
    }
}

bool vb_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position fact = {.position = number, .pay_cents = pay_cents};
    memcpy(fact.name, name, strlen(name) < sizeof fact.name ? strlen(name) : sizeof fact.name);
    fold_roster(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, 0);
    return true;
}

bool vb_defaults(const char *series, const shifts_line *lines, unsigned count, int64_t since_utc) {
    staff_defaults fact = {.line_count = (uint16_t)count};
    uint32_t tail_bytes = (uint32_t)(count * sizeof lines[0]);
    memset(sent, 0, sizeof sent);
    vb_id(fact.series, series);
    memcpy(sent, &fact, sizeof fact);
    if (tail_bytes > 0) memcpy(sent + sizeof fact, lines, tail_bytes);
    fold_roster(STAFF_SHIFTS_DEFAULTS_SET, sent, (uint32_t)sizeof fact + tail_bytes, since_utc * 1000000);
    return true;
}

bool vb_series(const char *series, const char *name) {
    venue_calendar_series_entry *entry = &staged_calendar.series[staged_calendar.n_series];
    if (staged_calendar.n_series >= VENUE_CALENDAR_SERIES_CAP) return false;
    vb_id(entry->series_id, series);
    memcpy(entry->name, name, strlen(name));
    staged_calendar.n_series++;
    return true;
}

static venue_calendar_entry *calendar_slot(const uint8_t identity[16]) {
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &staged_calendar.events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, 16) == 0) return entry;
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (staged_calendar.events[index].used == 0) return &staged_calendar.events[index];
    }
    return NULL;
}

bool vb_event(const vb_event_spec *event) {
    uint8_t identity[16];
    venue_calendar_entry *entry;
    vb_id(identity, event->event);
    entry = calendar_slot(identity);
    if (entry == NULL) return false;
    if (entry->used == 0) staged_calendar.n_events++;
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    memcpy(entry->core.event_id, identity, 16);
    entry->core.start_utc = vb_local(event->date, event->hour, event->minute);
    entry->core.end_utc = entry->core.start_utc + (int64_t)event->minutes_long * 60;
    entry->core.brand = 1;
    entry->core.status = event->status != 0 ? event->status : 1u;
    entry->core.kind = 1;
    memcpy(entry->name, event->name, strlen(event->name));
    if (event->series != NULL) vb_id(entry->series, event->series);
    return true;
}

bool vb_drop_event(const char *event) {
    uint8_t identity[16];
    venue_calendar_entry *entry;
    vb_id(identity, event);
    entry = calendar_slot(identity);
    if (entry == NULL || entry->used == 0) return false;
    memset(entry, 0, sizeof *entry);
    staged_calendar.n_events--;
    return true;
}

static staff_shift_row row_fact(const vb_row_spec *row) {
    staff_shift_row fact = {.position = row->position, .slot = row->slot, .flags = row->flags, .person = row->person,
                            .pay_cents = SHIFTS_NO_PAY};
    vb_id(fact.event, row->event);
    return fact;
}

bool vb_row(const vb_row_spec *row) {
    staff_shift_row fact = row_fact(row);
    fold_roster(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    return true;
}

bool vb_row_timed(const vb_row_spec *row, int16_t start_offset, int16_t end_offset, int32_t pay_cents) {
    staff_shift_row fact = row_fact(row);
    fact.start_offset = start_offset;
    fact.end_offset = end_offset;
    fact.pay_cents = pay_cents;
    fold_roster(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    return true;
}

bool vb_drop_row(const char *event, uint8_t position, uint8_t slot) {
    staff_row_drop drop = {.position = position, .slot = slot};
    vb_id(drop.event, event);
    fold_roster(STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop, 0);
    return true;
}

bool vb_note(const char *event, uint8_t position, uint8_t slot, const char *text) {
    staff_note note = {.position = position, .slot = slot, .note_bytes = (uint16_t)strlen(text)};
    vb_id(note.event, event);
    memset(sent, 0, sizeof sent);
    memcpy(sent, &note, sizeof note);
    memcpy(sent + sizeof note, text, note.note_bytes);
    fold_roster(STAFF_SHIFTS_NOTE_SET, sent, (uint32_t)sizeof note + note.note_bytes, 0);
    return true;
}

bool vb_frozen(const char *event, const char *series, int64_t start_utc, int64_t end_utc) {
    staff_frozen fact = {.start_utc = start_utc, .end_utc = end_utc};
    vb_id(fact.event, event);
    if (series != NULL) vb_id(fact.series, series);
    fold_roster(STAFF_SHIFTS_EVENT_FROZEN, &fact, sizeof fact, 0);
    return true;
}

static void identity_of(uint8_t identity[16], unsigned number) {
    memset(identity, 0, 16);
    identity[0] = 0xE7;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

bool vb_many_events(unsigned count, int64_t first_start) {
    for (unsigned number = 1; number <= count; number++) {
        venue_calendar_entry *entry = calendar_slot((uint8_t[16]){0});
        if (entry == NULL) return false;
        memset(entry, 0, sizeof *entry);
        identity_of(entry->core.event_id, number);
        entry->used = 1;
        entry->core.start_utc = first_start + (int64_t)number * 900;
        entry->core.end_utc = entry->core.start_utc + 3600;
        entry->core.brand = 1;
        entry->core.status = 1;
        entry->core.kind = 1;
        snprintf(entry->name, sizeof entry->name, "Night %03u", number);
        staged_calendar.n_events++;
    }
    return true;
}


static bool scene_people(void) {
    vb_person(VB_ALEX, "Alex Example", "alex@example.com", true);
    vb_person(VB_SAM, "Sam Sample", "sam@example.com", true);
    vb_person(VB_KIM, "Kim Sample", "kim@example.com", true);
    vb_person(VB_JO, "Jo Placeholder", "jo@example.com", true);
    vb_person(VB_ROBIN, "Robin Gone", "robin@example.com", false);
    return true;
}

static bool scene_positions(void) {
    return vb_position(VB_BARMAN, "barman", 7000) && vb_position(VB_HOST, "host", 6500) &&
           vb_position(VB_SECURITY, "security", SHIFTS_NO_PAY) && vb_position(VB_DOOR, "door", 6000) &&
           vb_position(VB_DJ, "dj", 9000);
}

static bool scene_calendar(void) {
    vb_event_spec friday = {VB_FRI, "2026-12-04", 22, 0, 420, "Velvet Friday", VB_VELVET, 0};
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL, 0};
    vb_event_spec sunday = {VB_SUN, "2026-12-06", 18, 0, 240, "Quiet Sunday", NULL, 0};
    vb_event_spec second = {VB_FRI2, "2026-12-11", 22, 0, 420, "Velvet Friday", VB_VELVET, 0};
    return vb_series(VB_VELVET, "Velvet Nights") && vb_series(VB_QUIET, "Quiet Sundays") && vb_event(&friday) &&
           vb_event(&lounge) && vb_event(&sunday) && vb_event(&second);
}

bool vb_scene(void) {
    static const shifts_line velvet[] = {{VB_BARMAN, 2, -60, 60}, {VB_HOST, 1, -30, 0}, {VB_SECURITY, 1, -15, 0}};
    if (!vb_open() || !scene_people() || !scene_positions() || !scene_calendar()) return false;
    return vb_defaults(VB_VELVET, velvet, 3, vb_local("2026-12-01", 12, 0)) && vb_publish();
}

staff_answered_shifts vb_answered(uint16_t tool, uint8_t outcome) {
    staff_answered_shifts answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                         .tool = tool, .caller = CALL_CALLER_PERSON},
                                              .starts = 0x0102030405060708u,
                                              .address = {.system = SYSTEM_NUMBER, .slot = STAFF_SLOT}},
                                      .outcome = outcome};
    return answered;
}

void vb_on_event(staff_answered_shifts *answered, const char *event) {
    vb_id(answered->event, event);
}

void vb_on_series(staff_answered_shifts *answered, const char *series) {
    vb_id(answered->series, series);
}

void vb_on_shift(staff_answered_shifts *answered, uint8_t position, uint8_t slot, uint32_t person) {
    answered->position = position;
    answered->slot = slot;
    answered->person = person;
}

evtest_rc vb_deliver(const staff_answered_shifts *answered, const char *tail, int64_t now_utc, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    staff_answered_shifts fixed = *answered;
    evtest_event event = {.kind = STAFF_ANSWERED_SHIFTS, .len = STAFF_ANSWERED_SHIFTS_BYTES + length, .payload = sent,
                          .time_us = now_utc * 1000000, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc vb_deliver_bytes(const staff_answered_shifts *answered, const unsigned char *tail, uint32_t length) {
    staff_answered_shifts fixed = *answered;
    evtest_event event = {.kind = STAFF_ANSWERED_SHIFTS, .len = STAFF_ANSWERED_SHIFTS_BYTES + length, .payload = sent,
                          .time_us = 1000000, .stored = true};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vb_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != STAFF_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vb_text(bool *is_error) {
    core_str_t text;
    if (!vb_rendered(&text, is_error)) return NULL;
    return text.ptr;
}

static bool same_reply(const char *expected, bool want_error) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(expected);
    if (!vb_rendered(&shown, &is_error) || is_error != want_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

static int64_t scene_now(void) {
    return vb_local("2026-12-01", 12, 0);
}

bool vb_says_at(const staff_answered_shifts *answered, int64_t now_utc, const char *expected) {
    if (vb_deliver(answered, "", now_utc, false) != EVTEST_OK) return false;
    return same_reply(expected, answered->outcome == STAFF_OUTCOME_REFUSED);
}

bool vb_says(const staff_answered_shifts *answered, const char *tail, const char *expected) {
    if (vb_deliver(answered, tail, scene_now(), false) != EVTEST_OK) return false;
    return same_reply(expected, answered->outcome == STAFF_OUTCOME_REFUSED);
}

bool vb_says_error(const staff_answered_shifts *answered, const char *tail, const char *expected) {
    if (vb_deliver(answered, tail, scene_now(), true) != EVTEST_OK) return false;
    return same_reply(expected, true);
}

bool vb_says_stored(const staff_answered_shifts *answered, const char *expected) {
    if (vb_deliver(answered, "", scene_now(), true) != EVTEST_OK) return false;
    return same_reply(expected, false);
}

bool vb_starts_with(const staff_answered_shifts *answered, const char *expected) {
    core_str_t shown;
    bool is_error = false;
    size_t length = strlen(expected);
    if (vb_deliver(answered, "", scene_now(), false) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return shown.len >= length && memcmp(shown.ptr, expected, length) == 0;
}

bool vb_contains(const staff_answered_shifts *answered, const char *part) {
    core_str_t shown;
    bool is_error = false;
    if (vb_deliver(answered, "", scene_now(), false) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return strstr(shown.ptr, part) != NULL;
}

bool vb_stored_contains(const staff_answered_shifts *answered, const char *part) {
    core_str_t shown;
    bool is_error = false;
    if (vb_deliver(answered, "", scene_now(), true) != EVTEST_OK || !vb_rendered(&shown, &is_error)) return false;
    return strstr(shown.ptr, part) != NULL;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vb_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vb_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    vb_direct_run *run = out->host;
    *bytes = run->with_scratch ? (uint32_t)sizeof scratch : 0u;
    memset(scratch, 0, sizeof scratch);
    return run->with_scratch ? scratch : NULL;
}

static vb_direct_run direct_state;

const vb_direct_run *vb_direct(const staff_answered_shifts *answered, const char *tail, uint32_t tail_bytes, bool with_scratch) {
    vb_direct_run *run = &direct_state;
    ev_view_read reads[] = {{.state = &staged_roster, .bytes = sizeof staged_roster},
                            {.state = &staged_calendar, .bytes = sizeof staged_calendar},
                            {.state = &staged_people, .bytes = sizeof staged_people}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = 3};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    ev_head head = {.len = STAFF_ANSWERED_SHIFTS_BYTES + tail_bytes, .kind = STAFF_ANSWERED_SHIFTS, .seq = 1,
                    .time_us = scene_now() * 1000000};
    unsigned char payload[STAFF_ANSWERED_SHIFTS_BYTES];
    memcpy(payload, answered, sizeof payload);
    memset(run, 0, sizeof *run);
    run->with_scratch = with_scratch;
    view_shifts_module.handlers[0].handle(&view, &head, payload, &out);
    return run;
}

bool vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (run->commits != 1u || run->reserved_kind != STAFF_CALL_REPLY || run->reserved_bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, run->bytes, sizeof fixed);
    if (fixed.bytes != run->reserved_bytes - CALL_REPLY_BYTES || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(run->bytes + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vb_fill_entries(unsigned count) {
    for (unsigned number = 1; number <= count; number++) {
        staff_shift_row fact = {.position = VB_DOOR, .slot = 1, .flags = STAFF_ROW_ADDED, .pay_cents = SHIFTS_NO_PAY};
        identity_of(fact.event, number);
        fold_roster(STAFF_SHIFTS_ROW_SET, &fact, sizeof fact, 0);
    }
    return true;
}

bool vb_add_doors(const char *event, unsigned count) {
    for (unsigned slot = 1; slot <= count; slot++) {
        vb_row_spec row = {event, VB_DOOR, (uint8_t)slot, STAFF_ROW_ADDED, 0};
        if (!vb_row(&row)) return false;
    }
    return true;
}

bool vb_series_with_defaults(unsigned count) {
    static const shifts_line lines[12] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0}, {1, 1, 0, 0},
                                          {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0}, {1, 1, 0, 0}, {2, 1, 0, 0}};
    char series[40];
    char name[32];
    for (unsigned number = 0; number < count; number++) {
        (void)snprintf(series, sizeof series, "e5000000-0000-4000-8000-0000000000%02u", number);
        (void)snprintf(name, sizeof name, "Invented Series %02u", number);
        if (!vb_series(series, name) || !vb_defaults(series, lines, 12, vb_local("2026-12-01", 12, 0))) return false;
    }
    return true;
}
